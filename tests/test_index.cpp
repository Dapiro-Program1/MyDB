#include "catch.hpp"
#include "index/HashIndex.h"

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace std;

namespace {
// Borra el .idx de prueba al crear y al destruir
struct TempIdx {
    string path;
    explicit TempIdx(const string& p) : path(p) { std::remove(path.c_str()); }
    ~TempIdx() { std::remove(path.c_str()); }
};

long long off(const HashIndex& idx, const string& key) {
    return static_cast<long long>(idx.find(key));
}
}

TEST_CASE("insert indexa la clave y find devuelve su offset", "[hashindex]") {
    HashIndex idx;
    idx.insert("1", 10);

    CHECK(idx.contains("1"));
    CHECK(off(idx, "1") == 10);
}

TEST_CASE("contains es falso para una clave no indexada", "[hashindex]") {
    HashIndex idx;
    CHECK_FALSE(idx.contains("nope"));
}

TEST_CASE("insert sobre una clave existente actualiza el offset", "[hashindex]") {
    HashIndex idx;
    idx.insert("1", 10);
    idx.insert("1", 99);

    CHECK(off(idx, "1") == 99);
}

TEST_CASE("find de una clave inexistente lanza out_of_range", "[hashindex]") {
    HashIndex idx;
    CHECK_THROWS_AS(idx.find("nope"), std::out_of_range);
}

TEST_CASE("clear vacia el indice en memoria", "[hashindex]") {
    HashIndex idx;
    idx.insert("1", 10);
    idx.clear();

    CHECK_FALSE(idx.contains("1"));
}

TEST_CASE("save y load conservan las entradas", "[hashindex]") {
    TempIdx t("t_index_roundtrip.idx");
    HashIndex a;
    a.insert("1", 10);
    a.insert("2", 25);
    a.insert("3", 40);
    a.save(t.path);

    HashIndex b;
    b.load(t.path);

    CHECK(off(b, "1") == 10);
    CHECK(off(b, "2") == 25);
    CHECK(off(b, "3") == 40);
}

TEST_CASE("load de un archivo inexistente deja el indice vacio", "[hashindex]") {
    HashIndex idx;
    idx.insert("1", 10);

    idx.load("t_index_no_existe.idx");

    CHECK_FALSE(idx.contains("1"));
}

TEST_CASE("load reemplaza el contenido previo en memoria", "[hashindex]") {
    TempIdx t("t_index_replace.idx");
    HashIndex a;
    a.insert("1", 10);
    a.save(t.path);

    HashIndex b;
    b.insert("viejo", 5);
    b.load(t.path);

    CHECK_FALSE(b.contains("viejo"));
    CHECK(b.contains("1"));
}

// SONDA: clave con espacios. Se espera RED con el formato actual "clave offset".
TEST_CASE("una clave con espacios sobrevive a save y load", "[hashindex][probe]") {
    TempIdx t("t_index_spaces.idx");
    HashIndex a;
    a.insert("alpha", 1);
    a.insert("Daniel Perez", 2);
    a.insert("zeta", 3);
    a.save(t.path);

    HashIndex b;
    b.load(t.path);

    CHECK(b.contains("alpha"));
    CHECK(b.contains("Daniel Perez"));
    CHECK(b.contains("zeta"));
}