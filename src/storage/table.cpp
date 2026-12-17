#include "table.h"
#include "fileManager.h"

#include <fstream>
#include <sstream>
#include <iostream>
#include <cstdio>

using namespace std;

Table::Table(const string& name){
        this->name = name;
        this->filePath = name + ".db";//También se puede usar la extensión .txt

        hashIndex.load(name + ".idx");//Carga el índice en el constructor
    }

bool Table::create(const vector<string>& columns) {

    ofstream file(filePath);

    if (!file.is_open()) {
        cout << "Error creando tabla\n";
        return false;
    }

    // Guardar columnas en la primera línea
    for (size_t i = 0; i < columns.size(); i++) {
        file << columns[i];

        if (i < columns.size() - 1)
            file << ",";
    }

    file << "\n";
    file.close();

    cout << "Tabla " << name << " creada\n";
    return true;
}

bool Table::insert(const vector<string>& values) {
    ifstream exists(filePath);
    if (!exists.good()) {
        cout << "La tabla " << name << " no existe\n";
        return false;
    }


    if (!validateRecord(values))
        return false;

    ofstream file(filePath, ios::app);

    if (!file.is_open()) {
        cout << "Error abriendo tabla\n";
        return false;
    }

    file.seekp(0, ios::end);         // NUEVO: fuerza el cursor al final antes de preguntarlo
    streampos offset = file.tellp();//Obtiene el offset donde comenzará el nuevo registro


    for (size_t i = 0; i < values.size(); i++) {

        file << values[i];

        if (i < values.size() - 1)
            file << ",";
    }

    file << "\n";
    file.close();

    //La primera columna será la clave indexada
    hashIndex.insert(values[0], offset);
    hashIndex.save(name + ".idx");

    cout << "Registro insertado\n";
    return true;
}

vector<vector<string>> Table::selectAll() {

    vector<vector<string>> rows;

    ifstream file(filePath);

    if (!file.is_open()) {
        cout << "Error leyendo tabla\n";
        return rows;
    }

    string line;

    while (getline(file, line)) {

        vector<string> row;
        string value;

        stringstream ss(line);

        while (getline(ss, value, ',')) {
            row.push_back(value);
        }

        rows.push_back(row);
    }

    file.close();

    // Mostrar resultado en consola
    /*for (const auto& row : rows) {//Tal vez tenga que eliminar esto en un futuro

        for (size_t i = 0; i < row.size(); i++) {

            cout << row[i];

            if (i < row.size() - 1)
                cout << " | ";
        }

        cout << endl;
    }*/

    return rows;
}

vector<string> Table::selectByKey(const string& key){
    
    vector<string> row;

    if(!hashIndex.contains(key))
        return row;

    ifstream file(filePath);

    if(!file.is_open())
        return row;

    streampos offset = hashIndex.find(key);

    file.seekg(offset);

    string line;
    getline(file, line);

    string value;
    stringstream ss(line);

    while (getline(ss, value, ','))
        row.push_back(value);

        if(!row.empty() && row[0] != key) return {};//Defensa: el offset no apunta a esa clave

    return row;
}

bool Table::validateRecord(const vector<string>& values) const {

    if (values.empty()) {
        cout << "Registro inválido\n";
        return false;
    }

    return true;
}

void Table::remove(){
    ifstream inFile(filePath);
    string header;

    getline(inFile, header);
    inFile.close();

    ofstream outFile(filePath, ios::trunc);//Limpia archivo
    
    if(outFile.is_open()){
        outFile << header << endl;
    }
    
    outFile.close();
    hashIndex.clear();//El .db quedó solo con el encabezado: ninguna clave sigue vigente
    hashIndex.save(name + ".idx");
}

void Table::drop(){
    //DROP debe ser idempotente: si el archivo ya no existe (doble DROP, o replay
    //del WAL tras un crash ya confirmado en disco) remove() falla en silencio;
    //eso no es un error para este método.
    //Usa ::remove, no remove, para no chocar con Table::remove()
    ::remove(filePath.c_str());
    ::remove((name + ".idx").c_str());
}

void Table::rebuildIndex(){
    hashIndex.clear();
 
    ifstream file(filePath);
 
    if(!file.is_open())
        return;
 
    string header;
    getline(file, header);              //la primera línea es la cabecera de columnas, no un registro
 
    streampos offset = file.tellg();
    string line;
 
    while(getline(file, line)){
        if(!line.empty()){
            stringstream ss(line);
            string key;
            getline(ss, key, ',');      //misma regla que insert(): la primera columna es la clave
            hashIndex.insert(key, offset);
        }
        offset = file.tellg();
    }
 
    file.close();
 
    hashIndex.save(name + ".idx");
}

int Table::getColumnIndex(const string& columnName){
    ifstream file(filePath);

    if (!file.is_open()) {//Identifica si el archivo "file" no está abierto
        cout << "Error leyendo tabla" << endl;
        return -1;

    }

    string header;
    getline(file, header);

    stringstream ss(header);
    string col;
    int index = 0;

    while(getline(ss, col, ',')){
        if(col == columnName) return index;
        index++;
    }
    
    return -1;
}