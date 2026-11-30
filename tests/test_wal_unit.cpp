#include "catch.hpp"
#include "storage/WAL.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

namespace {
const string LOG = "t_wal_unit.log";

// Deja el log limpio antes y después de cada test
struct TempLog {
    TempLog()  { std::remove(LOG.c_str()); }
    ~TempLog() { std::remove(LOG.c_str()); }
};

// Escribe contenido crudo en el log, antes de abrir el WAL
void writeRaw(const string& content) {
    ofstream out(LOG, ios::trunc);
    out << content;
}

using Ops = vector<string>;
}

TEST_CASE("append devuelve ids crecientes", "[walunit]") {
    TempLog t;
    WAL wal(LOG);

    int a = wal.append("INSERT|t|1");
    int b = wal.append("INSERT|t|2");

    CHECK(b == a + 1);
}

TEST_CASE("recover devuelve solo las operaciones sin COMMIT", "[walunit]") {
    TempLog t;
    WAL wal(LOG);

    int a = wal.append("INSERT|t|1");
    wal.commit(a);
    wal.append("INSERT|t|2");
    wal.flush();

    CHECK(wal.recover() == Ops{"INSERT|t|2"});
}

TEST_CASE("clear vacia el log y el WAL sigue siendo usable", "[walunit]") {
    TempLog t;
    WAL wal(LOG);

    wal.append("INSERT|t|1");
    wal.flush();
    wal.clear();
    CHECK(wal.recover().empty());

    wal.append("INSERT|t|2");
    wal.flush();
    CHECK(wal.recover() == Ops{"INSERT|t|2"});
}

TEST_CASE("lineas corruptas se ignoran sin abortar la recuperacion", "[walunit]") {
    TempLog t;
    writeRaw("basura sin separador\nBEGIN|x|ID_INVALIDO\nBEGIN|1|INSERT|t|OK\n");
    WAL wal(LOG);

    CHECK(wal.recover() == Ops{"INSERT|t|OK"});
}

TEST_CASE("ids de una sesion anterior no ocultan operaciones nuevas", "[walunit]") {
    // Log previo: operacion 1 ya confirmada
    TempLog t;
    writeRaw("BEGIN|1|INSERT|t|VIEJA\nCOMMIT|1\n");
    WAL wal(LOG);

    wal.append("INSERT|t|NUEVA");
    wal.flush();

    CHECK(wal.recover() == Ops{"INSERT|t|NUEVA"});
}

/*
Los primeros 4 casos son verificación y se espera que pasen. 
El quinto es una sonda: WAL inicia nextOperationId en 1 en cada 
construcción, así que sobre un log existente podría reutilizar un
id ya confirmado, y entonces recover() ocultaría la operación nueva. 
Puede fallar o no, según cómo el arranque limpie el log. Si falla, 
se trata con systematic-debugging: causa raíz, test que la fija y 
corrección mínima.
*/