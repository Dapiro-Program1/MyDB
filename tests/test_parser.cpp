#include "catch.hpp"
#include "test_helpers.h"

#include <algorithm>

using namespace std;
using namespace testutil;

TEST_CASE("las palabras clave no distinguen mayusculas y minusculas", "[parser]") {
    Session s("t_pa_case");
    s.run("create table t_pa_case (id, name);");
    s.run("insert into t_pa_case values (1, Daniel);");
    s.run("insert into t_pa_case values (2, Maria);");

    string out = s.run("select * from t_pa_case where id = 2;");

    CHECK(hasLine(out, "2 Maria"));
    CHECK_FALSE(hasLine(out, "1 Daniel"));
}

TEST_CASE("un operador distinto de = no se interpreta como igualdad", "[parser]") {
    Session s("t_pa_operator");
    s.run("CREATE TABLE t_pa_operator (id, name);");
    s.run("INSERT INTO t_pa_operator VALUES (1, Daniel);");
    s.run("INSERT INTO t_pa_operator VALUES (2, Maria);");

    string out = s.run("SELECT * FROM t_pa_operator WHERE id > 1;");

    CHECK(out.find("Operador no soportado en WHERE; solo se admite '='") != string::npos);
    CHECK_FALSE(hasLine(out, "1 Daniel"));
    CHECK_FALSE(hasLine(out, "2 Maria"));
}

TEST_CASE("el punto y coma final es opcional", "[parser]") {
    Session s("t_pa_nosemi");
    s.run("CREATE TABLE t_pa_nosemi (id, name)");
    s.run("INSERT INTO t_pa_nosemi VALUES (1, Daniel)");

    string out = s.run("SELECT * FROM t_pa_nosemi");

    CHECK(hasLine(out, "1 Daniel"));
}

TEST_CASE("los espacios alrededor de los valores se recortan", "[parser]") {
    Session s("t_pa_trim");
    s.run("CREATE TABLE t_pa_trim (id, name);");
    s.run("INSERT INTO t_pa_trim VALUES (  1 ,   Daniel  );");

    string out = s.run("SELECT * FROM t_pa_trim;");

    CHECK(hasLine(out, "1 Daniel"));
}

TEST_CASE("un comando desconocido se informa", "[parser]") {
    Session s("t_pa_unknown");

    string out = s.run("FOO BAR baz;");

    CHECK(lower(out).find("comando no reconocido") != string::npos);
}

TEST_CASE("CREATE TABLE con varias columnas guarda todas en el encabezado", "[parser]") {
    Session s("t_pa_cols");
    s.run("CREATE TABLE t_pa_cols (id, name, age);");

    ifstream f("t_pa_cols.db");
    string header;
    getline(f, header);
    header.erase(remove(header.begin(), header.end(), ' '), header.end());

    CHECK(header == "id,name,age");
}

// SONDA: execute() evalua query.back() sin comprobar que la entrada no este vacia
// (en la CLI, pulsar Enter envia una cadena vacia). Es comportamiento indefinido:
// puede pasar por casualidad, por eso es una sonda.
TEST_CASE("una entrada vacia no rompe el parser", "[parser][probe]") {
    Session s("t_pa_empty");

    CHECK_NOTHROW(s.run(""));
    CHECK_NOTHROW(s.run("   "));
}

// SONDA: parseInsert busca "VALUES" como subcadena y la encuentra dentro del nombre
// de la tabla (el mismo patron que rompio el WHERE).
TEST_CASE("un nombre de tabla que contiene VALUES no confunde al parser",
          "[parser][probe]") {
    Session s("t_pa_values_kw");
    TableFiles stray("t_");   // limpia lo que el parser cree que es la tabla
    s.run("CREATE TABLE t_pa_values_kw (id, name);");
    s.run("INSERT INTO t_pa_values_kw VALUES (1, Daniel);");

    string out = s.run("SELECT * FROM t_pa_values_kw;");

    CHECK(hasLine(out, "1 Daniel"));
}

// SONDA: Table::insert abre el archivo en modo append y lo crea si no existe,
// dejando una tabla sin encabezado ni schema.
TEST_CASE("INSERT en una tabla inexistente no crea el archivo", "[parser][probe]") {
    Session s("t_pa_ghost");

    s.run("INSERT INTO t_pa_ghost VALUES (1, Daniel);");

    CHECK_FALSE(fileExists("t_pa_ghost.db"));
}