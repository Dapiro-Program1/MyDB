// test_concurrency.cpp
// Varios hilos insertando y leyendo a la vez sobre una instancia compartida de executor,
// repartidos en dos tablas para comprobar también que los locks por tabla no se interfieren.
#include "../src/query/executor.h"
#include "../src/parser/parser.h"
#include "../src/storage/table.h"
#include <thread>
#include <atomic>
#include <chrono>
#include <set>
#include <streambuf>
#include <vector>
#include <iostream>
#include <cstdio>

using namespace std;

// Descarta todo lo que se escribe en cout durante la fase concurrente (los SELECT imprimen
// filas). No tiene estado, así que es seguro usarlo desde varios hilos a la vez.
class NullBuf : public streambuf {
protected:
    int overflow(int c) override { return c; }
    streamsize xsputn(const char*, streamsize n) override { return n; }
};

// Cuenta las filas de datos (excluye la cabecera con los nombres de columna)
static size_t contarFilas(const string& tabla){
    Table t(tabla);
    size_t n = 0;
    for(const auto& fila : t.selectAll())
        if(!fila.empty() && fila[0] != "id") n++;
    return n;
}

static void limpiar(const string& tabla){
    remove((tabla + ".db").c_str());
    remove((tabla + ".idx").c_str());
}

static int errores = 0;
static void comprobar(const string& descripcion, long long obtenido, long long esperado){
    bool ok = obtenido == esperado;
    cerr << (ok ? "[OK]   " : "[FAIL] ") << descripcion
         << ": " << obtenido << " (esperado: " << esperado << ")\n";
    if(!ok) errores++;
}

int main(){
    const vector<string> TABLAS = {"conc_a", "conc_b"};
    const int ESCRITORES = 4;     // por tabla
    const int INSERTS    = 50;    // por escritor
    const int LECTORES   = 4;     // por tabla
    const int LECTURAS   = 20;    // por lector

    for(const auto& t : TABLAS) limpiar(t);

    executor ex;                  // UNA instancia compartida por todos los hilos
    ex.recoverWAL();
    for(const auto& t : TABLAS) ex.createTable(t, {"id", "name"});

    atomic<int> excepciones{0};
    atomic<bool> escritoresListos{false};
    vector<thread> escritores, lectores;

    NullBuf nulo;
    streambuf* cout_original = cout.rdbuf(&nulo);
    auto inicio = chrono::steady_clock::now();

    // Escritores: ids únicos por (tabla, escritor, i) -> w*1000 + i dentro de cada tabla
    for(const auto& tabla : TABLAS){
        for(int w = 0; w < ESCRITORES; w++){
            escritores.emplace_back([&, tabla, w]{
                try{
                    for(int i = 0; i < INSERTS; i++)
                        ex.insert(tabla, {to_string(w * 1000 + i), "w" + to_string(w)});
                } catch(...){ excepciones++; }
            });
        }
    }

    // Lectores concurrentes con los escritores, cada uno con su propio parser.
    // Siguen leyendo hasta terminar sus lecturas y, como mínimo, mientras haya escritores activos.
    for(const auto& tabla : TABLAS){
        for(int r = 0; r < LECTORES; r++){
            lectores.emplace_back([&, tabla]{
                try{
                    parser p(ex);   // un parser por hilo; todos comparten el mismo executor
                    for(int k = 0; k < LECTURAS || !escritoresListos; k++)
                        p.execute("SELECT * FROM " + tabla);
                } catch(...){ excepciones++; }
            });
        }
    }

    for(auto& h : escritores) h.join();
    escritoresListos = true;
    for(auto& h : lectores) h.join();

    auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - inicio).count();
    cout.rdbuf(cout_original);

    cerr << "Fase concurrente: " << ESCRITORES * TABLAS.size() << " escritores, "
         << LECTORES * TABLAS.size() << " lectores, " << ms << " ms\n";
    comprobar("Excepciones en hilos", excepciones, 0);

    // Verificación tras el join (ya sin concurrencia)
    for(const auto& tabla : TABLAS){
        cerr << "--- " << tabla << " ---\n";
        size_t esperadas = ESCRITORES * INSERTS;
        size_t filas = contarFilas(tabla);
        comprobar("Filas insertadas", filas, esperadas);

        // Ninguna fila perdida, duplicada ni corrupta
        Table t(tabla);
        set<string> ids;
        long long repetidas = 0, mezcladas = 0;
        for(const auto& fila : t.selectAll()){
            if(fila.size() < 2 || fila[0] == "id") continue;
            if(!ids.insert(fila[0]).second) repetidas++;
            // el nombre "wN" debe corresponder al escritor que generó el id (id / 1000)
            if(fila[1] != "w" + to_string(stoi(fila[0]) / 1000)) mezcladas++;
        }
        comprobar("Ids repetidos", repetidas, 0);
        comprobar("Filas con datos mezclados", mezcladas, 0);

        // Todo id debe estar en el índice persistido y apuntar a su fila
        int sinIndice = 0, filaIncorrecta = 0;
        for(int w = 0; w < ESCRITORES; w++){
            for(int i = 0; i < INSERTS; i++){
                string k = to_string(w * 1000 + i);
                auto fila = t.selectByKey(k);
                if(fila.empty())      sinIndice++;        // la clave no está en el índice
                else if(fila[0] != k) filaIncorrecta++;   // está, pero apunta a otra fila
            }
        }
        comprobar("Sin entrada en el indice", sinIndice, 0);
        comprobar("Fila incorrecta (offset malo)", filaIncorrecta, 0);
    }

    // Si algún BEGIN quedó sin COMMIT, recoverWAL lo reinsertaría (duplicado)
    size_t antes = 0, despues = 0;
    for(const auto& t : TABLAS) antes += contarFilas(t);
    ex.recoverWAL();
    for(const auto& t : TABLAS) despues += contarFilas(t);
    comprobar("Duplicados tras recoverWAL", (long long)despues - (long long)antes, 0);

    cerr << (errores == 0 ? "RESULTADO: OK\n" : "RESULTADO: FALLO\n");
    return errores == 0 ? 0 : 1;
}
