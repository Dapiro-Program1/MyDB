#include "catch.hpp"
#include "storage/table.h"

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include <fstream>

using namespace std;

namespace {
// Aísla cada test: borra <name>.db y <name>.idx al crear y al destruir
struct TempTable {
    string name;
    explicit TempTable(const string& n) : name(n) { cleanup(); }
    ~TempTable() { cleanup(); }
    void cleanup() {
        std::remove((name + ".db").c_str());
        std::remove((name + ".idx").c_str());
        std::filesystem::remove_all(name + ".db");
    }
};

using Row = vector<string>;
}

TEST_CASE("create escribe solo el encabezado", "[table]") {
    TempTable t("t_table_create");
    Table table(t.name);

    REQUIRE(table.create({"id", "name"}));

    auto rows = table.selectAll();
    REQUIRE(rows.size() == 1);
    CHECK(rows[0] == Row{"id", "name"});
}

TEST_CASE("insert agrega filas despues del encabezado", "[table]") {
    TempTable t("t_table_insert");
    Table table(t.name);
    table.create({"id", "name"});

    REQUIRE(table.insert({"1", "Daniel"}));
    REQUIRE(table.insert({"2", "Ana"}));

    auto rows = table.selectAll();
    REQUIRE(rows.size() == 3);
    CHECK(rows[1] == Row{"1", "Daniel"});
    CHECK(rows[2] == Row{"2", "Ana"});
}

TEST_CASE("insert rechaza un registro vacio", "[table]") {
    TempTable t("t_table_empty");
    Table table(t.name);
    table.create({"id"});

    CHECK_FALSE(table.insert({}));
    CHECK(table.selectAll().size() == 1);
}

TEST_CASE("getColumnIndex: primera, ultima e inexistente", "[table]") {
    TempTable t("t_table_colidx");
    Table table(t.name);
    table.create({"id", "name", "age"});

    CHECK(table.getColumnIndex("id") == 0);
    CHECK(table.getColumnIndex("age") == 2);
    CHECK(table.getColumnIndex("nope") == -1);
}

TEST_CASE("selectByKey encuentra la fila 1, 2 y 3", "[table][index]") {
    TempTable t("t_table_bykey");
    Table table(t.name);
    table.create({"id", "name"});
    table.insert({"1", "Daniel"});
    table.insert({"2", "Ana"});
    table.insert({"3", "Luis"});

    CHECK(table.selectByKey("1") == Row{"1", "Daniel"});
    CHECK(table.selectByKey("2") == Row{"2", "Ana"});
    CHECK(table.selectByKey("3") == Row{"3", "Luis"});
}

TEST_CASE("selectByKey devuelve vacio si la clave no existe", "[table][index]") {
    TempTable t("t_table_nokey");
    Table table(t.name);
    table.create({"id", "name"});
    table.insert({"1", "Daniel"});

    CHECK(table.selectByKey("99").empty());
}

TEST_CASE("el indice persiste: una Table nueva lo carga del .idx", "[table][index]") {
    TempTable t("t_table_persist");
    {
        Table a(t.name);
        a.create({"id", "name"});
        a.insert({"1", "Daniel"});
        a.insert({"2", "Ana"});
    }
    Table b(t.name);

    CHECK(b.selectByKey("2") == Row{"2", "Ana"});
}

TEST_CASE("remove deja el encabezado y no deja claves obsoletas", "[table][delete]") {
    TempTable t("t_table_remove");
    Table table(t.name);
    table.create({"id", "name"});
    table.insert({"1", "Daniel"});
    table.insert({"2", "Ana"});

    table.remove();

    CHECK(table.selectAll().size() == 1);
    CHECK(table.selectByKey("1").empty());
}

TEST_CASE("remove limpia el indice: una clave borrada no devuelve filas nuevas",
          "[table][delete]") {
    TempTable t("t_table_stale");
    Table table(t.name);
    table.create({"id", "name"});
    table.insert({"1", "Daniel"});

    table.remove();
    table.insert({"2", "Maria"});   // reutiliza el offset de la fila 1

    CHECK(table.selectByKey("1").empty());
    CHECK(table.selectByKey("2") == Row{"2", "Maria"});
}

TEST_CASE("remove limpia tambien el .idx en disco", "[table][delete]") {
    TempTable t("t_table_stale_disk");
    {
        Table a(t.name);
        a.create({"id", "name"});
        a.insert({"1", "Daniel"});
        a.remove();
        a.insert({"2", "Maria"});
    }
    Table b(t.name);   // recarga el .idx desde disco

    CHECK(b.selectByKey("1").empty());
}

TEST_CASE("drop es idempotente si la tabla ya no existe", "[table][drop]") {
    TempTable t("t_table_drop_missing");

    Table table(t.name);

    CHECK(table.drop());
}

TEST_CASE("drop informa un error si no puede borrar el .db", "[table][drop]") {
    TempTable t("t_table_drop_error");
    std::filesystem::create_directory(t.name + ".db");
    {   // Directorio NO vacio: remove() lo rechaza tanto en Windows como en Linux
        std::ofstream keep(t.name + ".db/keep.txt");
        keep << "x";
    }

    Table table(t.name);

    CHECK_FALSE(table.drop());
    CHECK(std::filesystem::exists(t.name + ".db"));
}