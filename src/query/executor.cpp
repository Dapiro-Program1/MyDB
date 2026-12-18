#include"executor.h"
#include"../storage/table.h" //Llama a la clase table
#include "../parser/ast.h"
#include<iostream>
#include<cstdio>
#include<stdexcept>
#include <algorithm>
#include <cctype>

using namespace std;

//Definición de los miembros static
mutex executor::registryMutex;
map<string, shared_mutex> executor::tableLocks;

shared_mutex& executor::getTableLock(const string& tableName){
    // Normaliza a minúsculas: Windows trata "Users" y "USERS" como el mismo archivo,
    // así que ambos deben compartir el mismo lock.
    string key = tableName;
    transform(key.begin(), key.end(), key.begin(),
              [](unsigned char c){ return static_cast<char>(tolower(c)); });

    // El guard se destruye al salir: registryMutex solo se mantiene mientras se
    // busca/crea la entrada, NUNCA mientras se espera el lock de la tabla.
    lock_guard<mutex> guard(registryMutex);
    return tableLocks[key];   // operator[] la crea si no existe
}

void executor::createTable(const string& name, const vector<string>& columns){//Función encargada de crear la tabla
    // EXCLUSIVO y ANTES del WAL: así el orden del log coincide con el orden en que
    // se aplican los datos de esta tabla. Se mantiene hasta el final del método
    // (RAII), cubriendo append -> flush -> apply -> commit como una sola unidad.
    unique_lock<shared_mutex> lock(getTableLock(name));

    
    // Registra la operación completa en el WAL para poder recuperarla si el proceso falla.
    string operation = "CREATE|" + name;
    
    //Recorre cada nombre de columna en columns y lo añade a operation, precedido por |.
    for(const auto& colum : columns){//const auto& evita copiar cada elemento y garantiza que no se modifique.
        operation += "|" + colum;
    }

    // Guarda el registro antes de modificar el almacenamiento de la tabla.
    int id = wal.append(operation);
    wal.flush();

    // Crea el archivo de la tabla y escribe en él la definición de sus columnas.
    Table table(name);
    table.create(columns);

    // Marca la operación como completada después de crear la tabla correctamente.
    wal.commit(id);
}

//------------------------------------------------------
// Funciones
//------------------------------------------------------
//insert
void executor::insert(const string& name, const vector<string>& values){//Función encargada de insertar los valores
    unique_lock<shared_mutex> lock(getTableLock(name));

    string operation = "INSERT|" + name;
    for(const auto& value : values){
        operation += "|" + value;
    }

    int id = wal.append(operation);
    wal.flush();

    Table table(name);
    table.insert(values);

    wal.commit(id);   //reemplaza a wal.append("COMMIT") + flush
}

//selectAll
//Usa el HashIndex cuando la columna es la clave (la primera) y un Full Scan en los demás casos
void executor::selectAll(const ASTNode* ast){
    Table table(ast->tableName);

    auto printRow = [](const vector<string>& row){
        for(const auto& val : row) cout << val << " ";
        cout << endl;
    };

    if(!ast->hasWhere){
        for(const auto& row : table.selectAll()) printRow(row);
        return;
    }

    int col = table.getColumnIndex(ast->whereColumn);

    if(col == -1){
        cout << "Columna no encontrada" << endl;
        return;
    }

    if(col == 0){//La primera columna es la clave indexada -> búsqueda por HashIndex
        vector<string> row = table.selectByKey(ast->whereValue);

        if(row.empty()) cout << "Registro no encontrado" << endl;
        else printRow(row);

        return;
    }

    //Columna sin índice -> Full Scan (data[0] es el encabezado)
    auto data = table.selectAll();
    bool found = false;

    for(size_t i = 1; i < data.size(); i++){
        if(col < static_cast<int>(data[i].size()) && data[i][col] == ast->whereValue){
            printRow(data[i]);
            found = true;
        }
    }

    if(!found) cout << "Registro no encontrado" << endl;
}

//deleteAll
void executor::deleteAll(const string& name){
    unique_lock<shared_mutex> lock(getTableLock(name));
    
    string operation = "DELETE|" + name;
    int id = wal.append(operation);
    wal.flush();

    Table table(name);
    table.remove();

    wal.commit(id);
}

//dropTable
void executor::dropTable(const string& name){
    unique_lock<shared_mutex> lock(getTableLock(name));

    string operation = "DROP|" + name;
    int id = wal.append(operation);
    wal.flush();
 
    Table table(name);
    if(!table.drop()){
        cout << "Error eliminando tabla " << name << "\n";
        return;
    }

    cout << "Tabla eliminada\n";
    wal.commit(id);
}

//Execute
void executor::execute(ASTNode* ast){
    switch(ast->type){
        case CREATE:
            createTable(ast->tableName, ast->columns);
            break;
        
        case INSERT:
            insert(ast->tableName, ast->values);
            break;

        case SELECT:{
            // COMPARTIDO: cualquier cantidad de SELECT simultáneos sobre esta tabla,
            // pero se bloquea mientras un escritor tenga el lock exclusivo.
            // Seguro porque cada Table es local a esta llamada: los lectores no
            // comparten memoria, solo leen los mismos archivos.
            shared_lock<shared_mutex> lock(getTableLock(ast->tableName));

            //selectAll(ast);//De esta manera se recibe el AST, antes solo recibía un string
            selectAll(ast);// el shared_lock se libera al cerrar el bloque
            break;
        }
                                   
        case DELETE:
            deleteAll(ast->tableName);
            break;

        case DROP:
            dropTable(ast->tableName);
            break;

        default:
            cout << "Tipo de consulta desconocida" << endl;
    }
}

bool executor::replayOperation(const string& operation){
    vector<string> parts;
    string current;
 
    for(char c : operation){
        if(c == '|'){
            parts.push_back(current);
            current.clear();
        }
        else{
            current += c;
        }
    }
 
    parts.push_back(current);
 
    const string& type = parts[0];
 
    //Se usa Table directamente (no executor::insert, etc.) para NO volver a escribir en el WAL
    if(type == "INSERT"){
        if(parts.size() < 3) return true;
 
        Table table(parts[1]);
        vector<string> values(parts.begin() + 2, parts.end());
 
        //Idempotencia: el crash pudo ocurrir después de escribir la fila y antes del COMMIT
        for(const auto& row : table.selectAll()){
            if(row == values){
                //La fila ya está en el .db. Pero el crash también pudo ocurrir entre que
                //Table::insert() cerró el .db y guardó el .idx: ese hueco no se cierra solo
                //porque aquí NO se vuelve a llamar a insert(). Se reconstruye el índice desde
                //el .db (fuente de verdad) para garantizar que quede consistente.
                table.rebuildIndex();
                return true;
            }
        }
 
        return table.insert(values);
    }
 
    if(type == "CREATE"){
        if(parts.size() < 3) return true;
 
        Table table(parts[1]);
        return table.create(vector<string>(parts.begin() + 2, parts.end()));
    }
 
    if(type == "DELETE"){//Vaciar una tabla ya vacía no cambia nada: idempotente
        if(parts.size() < 2) return true;
 
        Table table(parts[1]);
        table.remove();
        return true;
    }
 
    if(type == "DROP"){//Misma ruta que la ejecución normal (Table::drop()); idempotente si ya no existe
        if(parts.size() < 2) return true;
 
        Table table(parts[1]);
        return table.drop();
    }
 
    return true;//Operación desconocida o malformada: se descarta
}
 
void executor::recoverWAL(){
    vector<string> operations = wal.recover();
 
    bool recoveryFailed = false;
    for(const auto& operation : operations){
        if(!replayOperation(operation))
            recoveryFailed = true;
    }
 
    //Solo se limpia si todas las operaciones pendientes se reaplicaron.
    //Así un DROP fallido permanece pendiente para reintentarlo después.
    if(!recoveryFailed){
        wal.clear();
    }
}