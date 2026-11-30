// tests/test_wal.cpp
// Durabilidad: se simula un crash escribiendo el WAL "a mano" (como habría quedado en disco
// si el proceso muriera en ese punto) y se verifica lo que hace el motor al arrancar.
// Compilar y ejecutar desde la raíz del proyecto (MyDB/).
#include "catch.hpp"

#ifdef _WIN32
    //windows.h (incluido por catch.hpp en Windows) define DELETE como macro
    //y choca con QueryType::DELETE de ast.h. Solo afecta a este binario de test.
    #undef DELETE
#endif

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../src/query/executor.h"
#include "../src/storage/table.h"

using namespace std;

namespace {

const string TABLE    = "wal_test_users";
const string WAL_PATH = "wal_test.log";

//Deja el entorno limpio antes y después de cada prueba
struct Entorno {
    Entorno()  { limpiar(); }
    ~Entorno() { limpiar(); }

    static void limpiar() {
        remove((TABLE + ".db").c_str());
        remove((TABLE + ".idx").c_str());
        remove(WAL_PATH.c_str());
    }
};

//Estado en disco previo al "crash": la tabla existe con su cabecera
void crearTabla() {
    Table t(TABLE);
    t.create({"id", "name"});
}

//Contenido exacto del WAL tal como quedó tras el crash
void escribirWAL(const string& contenido) {
    ofstream out(WAL_PATH, ios::trunc);
    out << contenido;
}

string leerWAL() {
    ifstream in(WAL_PATH);
    return string((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
}

//Todas las filas de la tabla; la posición 0 es la cabecera
vector<vector<string>> filas() {
    Table t(TABLE);
    return t.selectAll();
}

}

TEST_CASE("Crash tras registrar en el WAL y antes de aplicar: se reaplica", "[wal]") {
    Entorno e;
    crearTabla();
    escribirWAL("BEGIN|1|INSERT|" + TABLE + "|1|Daniel\n");            //sin COMMIT

    executor ex(WAL_PATH);
    ex.recoverWAL();

    auto rows = filas();
    REQUIRE(rows.size() == 2);
    CHECK(rows[1] == vector<string>{"1", "Daniel"});
    CHECK(leerWAL().empty());
}

TEST_CASE("Crash tras aplicar y antes del COMMIT: no duplica el registro", "[wal]") {
    Entorno e;
    crearTabla();
    { Table t(TABLE); t.insert({"1", "Daniel"}); }                    //el dato sí llegó a disco
    escribirWAL("BEGIN|1|INSERT|" + TABLE + "|1|Daniel\n");            //el COMMIT no

    executor ex(WAL_PATH);
    ex.recoverWAL();

    CHECK(filas().size() == 2);                                        //cabecera + 1 fila
    CHECK(leerWAL().empty());
}

TEST_CASE("Las operaciones con COMMIT se ignoran y las pendientes se reaplican en orden", "[wal]") {
    Entorno e;
    crearTabla();
    escribirWAL("BEGIN|1|INSERT|" + TABLE + "|1|Daniel\n"
                "COMMIT|1\n"
                "BEGIN|2|INSERT|" + TABLE + "|2|Maria\n"
                "BEGIN|3|INSERT|" + TABLE + "|3|Pedro\n");

    executor ex(WAL_PATH);
    ex.recoverWAL();

    auto rows = filas();
    REQUIRE(rows.size() == 3);                                         //la op. 1 (confirmada) no se reaplica
    CHECK(rows[1] == vector<string>{"2", "Maria"});
    CHECK(rows[2] == vector<string>{"3", "Pedro"});
}

TEST_CASE("Un registro truncado por el crash se descarta", "[wal]") {
    Entorno e;
    crearTabla();
    escribirWAL("BEGIN|1|INSERT|" + TABLE + "|1|Daniel\n"
                "BEGIN|2|INSERT|" + TABLE + "|2|Mar");                 //última línea sin '\n'

    executor ex(WAL_PATH);
    ex.recoverWAL();

    auto rows = filas();
    REQUIRE(rows.size() == 2);
    CHECK(rows[1] == vector<string>{"1", "Daniel"});
}

TEST_CASE("Un WAL solo con operaciones confirmadas se limpia al arrancar", "[wal]") {
    Entorno e;
    crearTabla();
    escribirWAL("BEGIN|1|INSERT|" + TABLE + "|1|Daniel\nCOMMIT|1\n");

    executor ex(WAL_PATH);
    ex.recoverWAL();

    CHECK(filas().size() == 1);
    CHECK(leerWAL().empty());                                          //evita choques de IDs entre sesiones
}

TEST_CASE("Executor confirma cada operación con COMMIT|id", "[wal]") {
    Entorno e;
    executor ex(WAL_PATH);
    ex.createTable(TABLE, {"id", "name"});
    ex.insert(TABLE, {"1", "Daniel"});

    string log = leerWAL();
    CHECK(log.find("COMMIT|1") != string::npos);
    CHECK(log.find("COMMIT|2") != string::npos);
    CHECK(log.find("BEGIN|3")  == string::npos);                       //"COMMIT" ya no se registra como operación
}