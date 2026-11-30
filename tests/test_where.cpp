#include "catch.hpp"
#include "test_helpers.h"

using namespace std;
using namespace testutil;

namespace {
void seed(Session& s, const string& t) {
    s.run("CREATE TABLE " + t + " (id, name);");
    s.run("INSERT INTO " + t + " VALUES (1, Daniel);");
    s.run("INSERT INTO " + t + " VALUES (2, Maria);");
    s.run("INSERT INTO " + t + " VALUES (3, Carlos);");
}
}

TEST_CASE("WHERE por id devuelve solo esa fila", "[where]") {
    Session s("t_wh_id");
    seed(s, "t_wh_id");

    string out = s.run("SELECT * FROM t_wh_id WHERE id = 2;");

    CHECK(hasLine(out, "2 Maria"));
    CHECK_FALSE(hasLine(out, "1 Daniel"));
    CHECK_FALSE(hasLine(out, "3 Carlos"));
}

TEST_CASE("WHERE con una clave inexistente no devuelve filas", "[where]") {
    Session s("t_wh_nokey");
    seed(s, "t_wh_nokey");

    string out = s.run("SELECT * FROM t_wh_nokey WHERE id = 99;");

    CHECK_FALSE(hasLine(out, "1 Daniel"));
    CHECK(lower(out).find("registro no encontrado") != string::npos);
}

// SONDA: execute() podria buscar whereValue en el indice de la primera columna
// sin mirar whereColumn.
TEST_CASE("WHERE por una columna que no es la clave", "[where][probe]") {
    Session s("t_wh_name");
    seed(s, "t_wh_name");

    string out = s.run("SELECT * FROM t_wh_name WHERE name = Maria;");

    CHECK(hasLine(out, "2 Maria"));
    CHECK_FALSE(hasLine(out, "1 Daniel"));
}

TEST_CASE("WHERE por una columna inexistente avisa y no devuelve filas",
          "[where][probe]") {
    Session s("t_wh_nocol");
    seed(s, "t_wh_nocol");

    string out = s.run("SELECT * FROM t_wh_nocol WHERE age = 20;");

    CHECK(lower(out).find("columna") != string::npos);
    CHECK_FALSE(hasLine(out, "1 Daniel"));
}

TEST_CASE("WHERE sobre una columna no clave devuelve todas las coincidencias",
          "[where][probe]") {
    Session s("t_wh_multi");
    seed(s, "t_wh_multi");
    s.run("INSERT INTO t_wh_multi VALUES (4, Maria);");

    string out = s.run("SELECT * FROM t_wh_multi WHERE name = Maria;");

    CHECK(hasLine(out, "2 Maria"));
    CHECK(hasLine(out, "4 Maria"));
}

// SONDA: el nombre de la tabla contiene la palabra WHERE
TEST_CASE("un nombre de tabla que contiene WHERE no confunde al parser",
          "[where][probe]") {
    Session s("t_where_kw");
    seed(s, "t_where_kw");

    string out = s.run("SELECT * FROM t_where_kw WHERE id = 2;");

    CHECK(hasLine(out, "2 Maria"));
    CHECK_FALSE(hasLine(out, "1 Daniel"));
}