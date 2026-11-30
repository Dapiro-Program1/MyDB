// Benchmark de insercion masiva y consultas por clave.
// Uso: bench_insert_query.exe [N1 N2 ...]   (por defecto: 1000 2000 5000)
#include "test_helpers.h"   // captureStdout, TableFiles
#include "storage/table.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace std;
using namespace testutil;
using Clock = chrono::steady_clock;

namespace {

double msSince(Clock::time_point t0) {
    return chrono::duration<double, milli>(Clock::now() - t0).count();
}

// Full Scan: recorre todas las filas buscando la clave en la primera columna
bool fullScanFind(Table& table, const string& key) {
    auto rows = table.selectAll();
    for (size_t i = 1; i < rows.size(); i++)   // rows[0] es el encabezado
        if (!rows[i].empty() && rows[i][0] == key) return true;
    return false;
}

struct Result {
    int n;
    double insertMs;
    double scanWarmUs, hashWarmUs, scanColdUs, hashColdUs;
};

Result runCase(int n) {
    const string name = "bench_n" + to_string(n);
    const string key = to_string(n);   // la ultima fila: peor caso del Full Scan
    TableFiles files(name);            // se declara antes que el executor: se borra al final
    executor ex(name + ".wal");
    Result r{n, 0, 0, 0, 0, 0};

    // ---- Insercion masiva (WAL + locks + Table + HashIndex) ----
    captureStdout([&] { ex.createTable(name, {"id", "name"}); });
    auto t0 = Clock::now();
    captureStdout([&] {
        for (int i = 1; i <= n; i++)
            ex.insert(name, {to_string(i), "Usuario" + to_string(i)});
    });
    r.insertMs = msSince(t0);

    // ---- Consultas ----
    const int scanReps = 50, hashReps = 1000, coldReps = 50;
    bool ok = true;

    {   // Warm: un solo Table reutilizado
        Table table(name);

        t0 = Clock::now();
        for (int i = 0; i < scanReps; i++) ok = fullScanFind(table, key) && ok;
        r.scanWarmUs = msSince(t0) * 1000.0 / scanReps;

        t0 = Clock::now();
        for (int i = 0; i < hashReps; i++) ok = !table.selectByKey(key).empty() && ok;
        r.hashWarmUs = msSince(t0) * 1000.0 / hashReps;
    }

    // Cold: un Table nuevo por consulta (el constructor carga el .idx completo)
    t0 = Clock::now();
    for (int i = 0; i < coldReps; i++) { Table t(name); ok = fullScanFind(t, key) && ok; }
    r.scanColdUs = msSince(t0) * 1000.0 / coldReps;

    t0 = Clock::now();
    for (int i = 0; i < coldReps; i++) { Table t(name); ok = !t.selectByKey(key).empty() && ok; }
    r.hashColdUs = msSince(t0) * 1000.0 / coldReps;

    if (!ok) cerr << "ADVERTENCIA: alguna consulta no encontro la clave " << key << "\n";
    return r;
}

// Reparte el costo de insertar: Table reutilizado vs Table nuevo por fila (como hace
// el Executor). La diferencia hasta el tiempo del Executor es WAL + locks.
void insertBreakdown(int n) {
    TableFiles fa("bench_split_a"), fb("bench_split_b");
    double reuseUs = 0, freshUs = 0;

    captureStdout([&] {
        Table t("bench_split_a");
        t.create({"id", "name"});
        auto t0 = Clock::now();
        for (int i = 1; i <= n; i++) t.insert({to_string(i), "Usuario" + to_string(i)});
        reuseUs = msSince(t0) * 1000.0 / n;

        Table(fb.name).create({"id", "name"});
        t0 = Clock::now();
        for (int i = 1; i <= n; i++) {
            Table fresh(fb.name);
            fresh.insert({to_string(i), "Usuario" + to_string(i)});
        }
        freshUs = msSince(t0) * 1000.0 / n;
    });

    cout << "\nDescomposicion de la insercion (N = " << n << "):\n"
         << "  Table reutilizado (append al .db + guardar .idx): " << reuseUs << " us/op\n"
         << "  Table nuevo por fila (+ cargar el .idx):          " << freshUs << " us/op\n";
}

}  // namespace

int main(int argc, char** argv) {
    vector<int> sizes;
    for (int i = 1; i < argc; i++) sizes.push_back(stoi(argv[i]));
    if (sizes.empty()) sizes = {1000, 2000, 5000};

    vector<Result> results;
    for (int n : sizes) {
        cerr << "Ejecutando N = " << n << " ...\n";
        results.push_back(runCase(n));
    }

    cout << fixed << setprecision(1);
    cout << "\n| N | Insercion total (ms) | Insercion (us/op) | Full Scan warm (us) | Hash warm (us) | Speedup warm | Full Scan cold (us) | Hash cold (us) | Speedup cold |\n";
    cout << "|---|---|---|---|---|---|---|---|---|\n";
    for (const auto& r : results) {
        cout << "| " << r.n
             << " | " << r.insertMs
             << " | " << r.insertMs * 1000.0 / r.n
             << " | " << r.scanWarmUs
             << " | " << r.hashWarmUs
             << " | " << r.scanWarmUs / r.hashWarmUs << "x"
             << " | " << r.scanColdUs
             << " | " << r.hashColdUs
             << " | " << r.scanColdUs / r.hashColdUs << "x |\n";
    }

    insertBreakdown(sizes.front());//Averiguamos cuanto cuesta insertar con Table reutilizado vs Table nuevo por fila

    return 0;
}