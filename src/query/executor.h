#ifndef EXECUTOR_H
#define EXECUTOR_H

#include<string>
#include<vector>
#include<map>
#include<mutex>          // std::mutex, std::lock_guard, std::unique_lock
#include<shared_mutex>   // std::shared_mutex, std::shared_lock (C++17)
#include "../parser/ast.h"
#include "../storage/WAL.h"

using namespace std;

class executor{
    private:
        WAL wal;
        bool replayOperation(const string& operation);//Ahora esto devolvera boolean
        // ---- Registro de locks por tabla ----
        // static: compartido por TODAS las instancias (protege archivos, no objetos).
        static mutex registryMutex;                    // protege solo el mapa de abajo
        static map<string, shared_mutex> tableLocks;   // nombre de tabla -> su lock
        // Devuelve el lock de la tabla (lo crea la primera vez). Las referencias a elementos de std::map siguen válidas aunque se inserten más tablas.
        static shared_mutex& getTableLock(const string& tableName);

    public:
        void createTable(const string& name, const vector<string>& columns);
        void insert(const string& name, const vector<string>& values);
        void selectAll(const ASTNode* ast);
        void deleteAll(const string& name);
        void dropTable(const string& name);
        void execute(ASTNode* ast);
        void recoverWAL();
        explicit executor(const string& walPath = "storage/wal.log") : wal(walPath) {}
        /*
        - WAL ya recibe const string& path en su constructor, así que no hay que tocar WAL.h ni WAL.cpp.
        - El valor por defecto es el mismo que el de WAL, así que el comportamiento en producción no cambia.
        - Es un cambio de interfaz pequeño, y es el que hace que el Executor sea testeable sin ensuciar el WAL real.
        */
};

#endif