#include "catch.hpp"
#include "test_helpers.h"

#include <algorithm>
#include <filesystem>

using namespace std;
using namespace testutil;

TEST_CASE("CREATE TABLE crea el archivo con el encabezado", "[executor]") {
    Session s("t_exec_create");

    string out = s.run("CREATE TABLE t_exec_create (id, name);");

    CHECK(hasLine(out, "Tabla t_exec_create creada"));
    ifstream f("t_exec_create.db");
    string header;
    getline(f, header);
    header.erase(remove(header.begin(), header.end(), ' '), header.end());
    CHECK(header == "id,name");
}

TEST_CASE("INSERT y SELECT * devuelven las filas insertadas", "[executor]") {
    Session s("t_exec_select");
    s.run("CREATE TABLE t_exec_select (id, name);");
    s.run("INSERT INTO t_exec_select VALUES (1, Daniel);");
    s.run("INSERT INTO t_exec_select VALUES (2, Maria);");

    string out = s.run("SELECT * FROM t_exec_select;");

    CHECK(hasLine(out, "1 Daniel"));
    CHECK(hasLine(out, "2 Maria"));
}

TEST_CASE("DELETE FROM deja la tabla sin filas", "[executor]") {
    Session s("t_exec_delete");
    s.run("CREATE TABLE t_exec_delete (id, name);");
    s.run("INSERT INTO t_exec_delete VALUES (1, Daniel);");
    s.run("INSERT INTO t_exec_delete VALUES (2, Maria);");

    s.run("DELETE FROM t_exec_delete;");
    string out = s.run("SELECT * FROM t_exec_delete;");

    CHECK_FALSE(hasLine(out, "1 Daniel"));
    CHECK_FALSE(hasLine(out, "2 Maria"));
}

// SONDA: dropTable podria borrar "storage/<tabla>.tbl" en vez de <tabla>.db
TEST_CASE("DROP TABLE elimina los archivos de la tabla", "[executor][probe]") {
    Session s("t_exec_drop");
    s.run("CREATE TABLE t_exec_drop (id, name);");
    s.run("INSERT INTO t_exec_drop VALUES (1, Daniel);");

    s.run("DROP TABLE t_exec_drop;");

    CHECK_FALSE(fileExists("t_exec_drop.db"));
    CHECK_FALSE(fileExists("t_exec_drop.idx"));
}

TEST_CASE("DROP TABLE informa un error de borrado y no confirma el WAL", "[executor][drop]") {
    Session s("t_exec_drop_error");
    std::filesystem::create_directory("t_exec_drop_error.db");
    {   // Directorio NO vacio: remove() lo rechaza tanto en Windows como en Linux
        ofstream keep("t_exec_drop_error.db/keep.txt");
        keep << "x";
    }

    string out = s.run("DROP TABLE t_exec_drop_error;");

    CHECK(hasLine(out, "Error eliminando tabla t_exec_drop_error"));
    CHECK(std::filesystem::exists("t_exec_drop_error.db"));

    string recoveryOut = captureStdout([&] { s.ex.recoverWAL(); });
    CHECK(recoveryOut.empty());

    WAL wal(s.files.name + ".wal");
    CHECK_FALSE(wal.recover().empty());
}

TEST_CASE("SELECT sobre una tabla inexistente no lanza excepcion", "[executor]") {
    Session s("t_exec_missing");

    CHECK_NOTHROW(s.run("SELECT * FROM t_exec_missing;"));
}

// SONDA: si CREATE/DELETE/DROP no escriben COMMIT, recoverWAL() los reaplica
// al arrancar: un CREATE pendiente vuelve a truncar la tabla y pierde sus datos.
TEST_CASE("todas las operaciones de escritura quedan confirmadas en el WAL",
          "[executor][wal][probe]") {
    Session s("t_exec_commit");
    s.run("CREATE TABLE t_exec_commit (id, name);");
    s.run("INSERT INTO t_exec_commit VALUES (1, Daniel);");
    s.run("DELETE FROM t_exec_commit;");
    s.run("DROP TABLE t_exec_commit;");

    WAL wal(s.files.name + ".wal");

    CHECK(wal.recover().empty());
}