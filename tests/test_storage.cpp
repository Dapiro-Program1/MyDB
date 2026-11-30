#include "catch.hpp"
#include "storage/fileManager.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

namespace {
struct TempDb {
    string path;
    explicit TempDb(const string& p) : path(p) { std::remove(path.c_str()); }
    ~TempDb() { std::remove(path.c_str()); }
};

// Página de PAGE_SIZE bytes: text al inicio y el resto en cero
vector<char> makePage(const string& text) {
    vector<char> page(PAGE_SIZE, 0);
    copy(text.begin(), text.end(), page.begin());
    return page;
}

long long fileSize(const string& path) {
    ifstream f(path, ios::binary | ios::ate);
    return static_cast<long long>(f.tellg());
}
}

TEST_CASE("create genera un archivo de una pagina", "[storage]") {
    TempDb t("t_storage_create.db");
    FileManager fm;

    REQUIRE(fm.create(t.path));
    CHECK(fileSize(t.path) == PAGE_SIZE);

    vector<char> buf(PAGE_SIZE);
    CHECK(fm.readPage(0, buf.data()));
}

TEST_CASE("open de un archivo inexistente devuelve false", "[storage]") {
    FileManager fm;
    CHECK_FALSE(fm.open("t_storage_no_existe.db"));
}

TEST_CASE("allocatePage devuelve paginas consecutivas desde la 1", "[storage]") {
    TempDb t("t_storage_alloc.db");
    FileManager fm;
    REQUIRE(fm.create(t.path));

    CHECK(fm.allocatePage() == 1);
    CHECK(fm.allocatePage() == 2);
    CHECK(fileSize(t.path) == 3 * PAGE_SIZE);
}

TEST_CASE("writePage y readPage hacen round trip", "[storage]") {
    TempDb t("t_storage_rw.db");
    FileManager fm;
    REQUIRE(fm.create(t.path));
    uint32_t p = fm.allocatePage();

    vector<char> data = makePage("Hola Mundo!");
    REQUIRE(fm.writePage(p, data.data()));

    vector<char> out(PAGE_SIZE);
    REQUIRE(fm.readPage(p, out.data()));
    CHECK(out == data);
}

TEST_CASE("leer o escribir fuera de rango devuelve false", "[storage]") {
    TempDb t("t_storage_range.db");
    FileManager fm;
    REQUIRE(fm.create(t.path));

    vector<char> buf(PAGE_SIZE);
    CHECK_FALSE(fm.readPage(5, buf.data()));
    CHECK_FALSE(fm.writePage(5, buf.data()));
}

TEST_CASE("las paginas son independientes entre si", "[storage]") {
    TempDb t("t_storage_indep.db");
    FileManager fm;
    REQUIRE(fm.create(t.path));
    uint32_t p1 = fm.allocatePage();
    uint32_t p2 = fm.allocatePage();

    REQUIRE(fm.writePage(p1, makePage("uno").data()));
    REQUIRE(fm.writePage(p2, makePage("dos").data()));

    vector<char> out(PAGE_SIZE);
    REQUIRE(fm.readPage(p1, out.data()));
    CHECK(out == makePage("uno"));
    REQUIRE(fm.readPage(p2, out.data()));
    CHECK(out == makePage("dos"));
}

TEST_CASE("los datos y el conteo de paginas persisten al reabrir", "[storage]") {
    TempDb t("t_storage_persist.db");
    {
        FileManager a;
        REQUIRE(a.create(t.path));
        uint32_t p = a.allocatePage();
        REQUIRE(a.writePage(p, makePage("persistente").data()));
    }

    FileManager b;
    REQUIRE(b.open(t.path));

    vector<char> out(PAGE_SIZE);
    REQUIRE(b.readPage(1, out.data()));
    CHECK(out == makePage("persistente"));
    CHECK(b.allocatePage() == 2);
}

// SONDA: open() no comprueba que la lectura de la cabecera haya funcionado
TEST_CASE("open de un archivo vacio devuelve false", "[storage][probe]") {
    TempDb t("t_storage_empty.db");
    ofstream out(t.path, ios::binary);
    out.close();

    FileManager fm;
    CHECK_FALSE(fm.open(t.path));
}

// SONDA: la pagina 0 es la cabecera; writePage(0) la sobrescribiria
TEST_CASE("writePage rechaza la pagina 0 (cabecera)", "[storage][probe]") {
    TempDb t("t_storage_header.db");
    FileManager fm;
    REQUIRE(fm.create(t.path));

    vector<char> junk = makePage("junk");
    CHECK_FALSE(fm.writePage(0, junk.data()));
}