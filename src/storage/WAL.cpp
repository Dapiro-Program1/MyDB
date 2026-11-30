//Pruebas del WAL aislado
#include "WAL.h"
#include <iostream>
#include <stdexcept>
#include <set>
#include <mutex>

using namespace std;

WAL::WAL(const string& path) : filePath(path), nextOperationId(1){//Las operaciones se agregarán al final para no destruir las operaciones anteriores.
    //El WAL se abre en modo append, por lo que no sobreescribe registros anteriores
    logFile.open(filePath, ios::app);

    if(!logFile.is_open()){
        throw runtime_error("No se pudo abrir el archivo WAL");
    }

    // Continúa la numeración del log existente: evita reutilizar ids de sesiones
    // anteriores, que harían que un COMMIT viejo confirme una operación nueva.
    ifstream existing(filePath);
    string line;

    while(getline(existing, line)){
        size_t first = line.find('|');

        if(first == string::npos){
            continue;
        }

        size_t second = line.find('|', first + 1);

        try{
            int id = stoi(line.substr(first + 1,
                          second == string::npos ? string::npos : second - first - 1));

            if(id >= nextOperationId){
                nextOperationId = id + 1;
            }
        }
        catch(const exception&){
            continue;   // línea corrupta: se ignora
        }
    }
}

WAL::~WAL(){
    if(logFile.is_open()){
        logFile.close();
    }
}

int WAL::append(const string& operation){//Agrega la operación al WAL
    // lock_guard (RAII): toma el lock aquí y lo libera automáticamente al salir del método, incluso si se lanza una excepción (throw runtime_error).

    lock_guard<mutex> lock(mtx);
    
    if(!logFile.is_open()){
        throw runtime_error("El archivo WAL no está abierto");
    }

    // nextOperationId++ es lectura+escritura: sin el lock, dos hilos podrían leer el mismo valor y generar IDs duplicados.
    int operationId = nextOperationId++;

    logFile << "BEGIN|" << operationId << "|" << operation << '\n';

    if(logFile.fail()){
        throw runtime_error("Error al escribir en el WAL");
    }

    return operationId;
}

void WAL::flush(){//Se asegura que lo registrado en el WAL quede escrito antes de modificar datos
    lock_guard<mutex> lock(mtx); //El flush también toca logFile

    if(!logFile.is_open()){
        throw runtime_error("El archivo WAL no esta abierto");
    }

    logFile.flush();

    if(logFile.fail()){
        throw runtime_error("Error al guardar el WAL");
    }
}

vector<string> WAL::recover(){
    lock_guard<mutex> lock(mtx); //Bloquea mientras lee para que ningún append/commit escriba a mitad de la lectura y para que el flush() inicial y el ifstream vean un archivo consistente.
    vector<string> operations;

    if(logFile.is_open()){
        logFile.flush();
    }

    ifstream input(filePath);

    if(!input.is_open()){
        return operations;
    }

    vector<pair<int, string>> begins;   //(id, operación) en el orden registrado
    set<int> commits;                   //ids confirmados

    string line;

    while(getline(input, line)){
        //Línea sin '\n' final (getline llegó a EOF): escritura truncada por el crash, se descarta
        if(input.eof()){
            break;
        }

        if(line.empty()){
            continue;
        }

        size_t firstSeparator = line.find('|');

        if(firstSeparator == string::npos){
            continue;
        }

        string type = line.substr(0, firstSeparator);

        try{
            if(type == "BEGIN"){//BEGIN|ID|operación
                size_t secondSeparator = line.find('|', firstSeparator + 1);

                if(secondSeparator == string::npos){
                    continue;
                }

                int id = stoi(line.substr(firstSeparator + 1, secondSeparator - firstSeparator - 1));
                begins.push_back({id, line.substr(secondSeparator + 1)});
            }
            else if(type == "COMMIT"){//COMMIT|ID
                commits.insert(stoi(line.substr(firstSeparator + 1)));
            }
        }
        catch(const exception&){
            continue;//Línea corrupta: se ignora
        }
    }

    input.close();

    for(const auto& entry : begins){
        if(commits.find(entry.first) == commits.end()){
            operations.push_back(entry.second);
        }
    }

    return operations;
}

void WAL::clear(){//Después de recuperar correctamente deja el wal completamente vacío
    lock_guard<mutex> lock(mtx); //clear() cierra y reabre logFile. Sin lock, otro hilo podría hacer append() justo cuando el flujo está cerrado y recibir "WAL no está abierto".
 
    if(logFile.is_open()){
        logFile.close();
    }

    //Vacía completamente el archivo
    ofstream clearFile(filePath, ios::trunc);

    if(!clearFile.is_open()){
        throw runtime_error("No se pudo limpiar el WAL");
    }

    clearFile.close();

    //Vuelve a abrir para futuras operaciones
    logFile.open(filePath, ios::app);

    if(!logFile.is_open()){
        throw runtime_error("No se pudo reabrir el WAL");
    }
}

void WAL::commit(int operationId){
    lock_guard<mutex> lock(mtx);
    
    if(!logFile.is_open()){
        throw runtime_error("El archivo WAL no está abierto");
    }

    logFile << "COMMIT|"
            << operationId
            << '\n';

    if (logFile.fail()){
        throw runtime_error("Error al registrar el COMMIT en el WAL");
    }
    
    logFile.flush();

    if(logFile.fail()){
        throw runtime_error("Error al guardar el COMMIT en el WAL");
    }
}