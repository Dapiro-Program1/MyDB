#pragma once

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "../src/parser/parser.h"
#include "../src/query/executor.h"

namespace testutil {

// Ejecuta f() y devuelve todo lo que escribió en std::cout
inline std::string captureStdout(const std::function<void()>& f) {
    std::ostringstream buffer;
    std::streambuf* old = std::cout.rdbuf(buffer.rdbuf());
    try { f(); } catch (...) { std::cout.rdbuf(old); throw; }
    std::cout.rdbuf(old);
    return buffer.str();
}

inline std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

inline std::string trimRight(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
    return s;
}

// true si alguna línea de text coincide con expected (sin distinguir mayúsculas
// ni espacios al final)
inline bool hasLine(const std::string& text, const std::string& expected) {
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (lower(trimRight(line)) == lower(trimRight(expected))) return true;
    }
    return false;
}

inline bool fileExists(const std::string& path) {
    std::ifstream f(path);
    return f.good();
}

// Borra <name>.db, <name>.idx y <name>.wal al crear y al destruir
struct TableFiles {
    std::string name;
    explicit TableFiles(const std::string& n) : name(n) { clean(); }
    ~TableFiles() { clean(); }
    void clean() {
        std::remove((name + ".db").c_str());
        std::remove((name + ".idx").c_str());
        std::remove((name + ".wal").c_str());
        std::filesystem::remove_all(name + ".db");
    }
};

// Motor completo con WAL propio. Orden de miembros = orden de construcción:
// files -> ex -> p; al destruir, el WAL se cierra antes de borrar los archivos.
struct Session {
    TableFiles files;
    executor ex;
    parser p;

    explicit Session(const std::string& name)
        : files(name), ex(name + ".wal"), p(ex) {}

    std::string run(const std::string& sql) {
        return captureStdout([&] { p.execute(sql); });
    }
};

}  // namespace testutil