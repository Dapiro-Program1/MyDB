//En esta prueba ya no se hace uso de table::insert() para guardar los datos, ya no se hace esto porque esa función llama a hashIndex en cada inserción y eso contaminaría la prueba con el costo de la persistencia.
#include "../src/index/HashIndex.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <chrono>

using namespace std;
using namespace chrono;


// ---------------------------------------------------------
// FULL SCAN
// ---------------------------------------------------------
vector<string> fullScan(const string& filename, const string& key)
{
    ifstream file(filename);

    if (!file.is_open())
        return {};

    string line;

    // Ignorar encabezado
    getline(file, line);

    while (getline(file, line))
    {
        stringstream ss(line);
        string value;

        getline(ss, value, ',');

        if (value == key)
        {
            vector<string> row;
            stringstream rowStream(line);

            while (getline(rowStream, value, ','))
                row.push_back(value);

            return row;
        }
    }

    return {};
}


// ---------------------------------------------------------
// CREAR DATOS DE PRUEBA
// ---------------------------------------------------------
void createTestTable(
    const string& filename,
    int numberOfRecords)
{
    ofstream file(filename);

    if (!file.is_open())
    {
        cout << "Error creando archivo de prueba.\n";
        return;
    }

    // Encabezado
    file << "id,name\n";

    for (int i = 1; i <= numberOfRecords; i++)
    {
        file << i << ",Usuario" << i << "\n";
    }

    file.close();
}


// ---------------------------------------------------------
// CONSTRUIR HASH INDEX
// ---------------------------------------------------------
void buildIndex(
    const string& dbFile,
    const string& indexFile)
{
    ifstream file(dbFile);

    if (!file.is_open())
    {
        cout << "Error abriendo tabla.\n";
        return;
    }

    HashIndex index;

    string line;

    // Ignorar encabezado
    getline(file, line);

    while (true)
    {
        streampos offset = file.tellg();

        if (!getline(file, line))
            break;

        stringstream ss(line);
        string key;

        getline(ss, key, ',');

        index.insert(key, offset);//El índice se construye aquí
    }

    file.close();

    // Guardar UNA sola vez
    index.save(indexFile);
}


// ---------------------------------------------------------
// BUSQUEDA MEDIANTE HASH INDEX
// ---------------------------------------------------------
vector<string> indexSearch(
    const string& dbFile,
    const string& indexFile,
    const string& key)
{
    HashIndex index;

    if (!index.load(indexFile))
        return {};

    if (!index.contains(key))
        return {};

    streampos offset = index.find(key);

    ifstream file(dbFile);

    if (!file.is_open())
        return {};

    file.seekg(offset);

    string line;

    if (!getline(file, line))
        return {};

    vector<string> row;
    string value;

    stringstream ss(line);

    while (getline(ss, value, ','))
        row.push_back(value);

    return row;
}


// ---------------------------------------------------------
// MAIN
// ---------------------------------------------------------
int main()
{
    const string dbFile = "benchmark.db";
    const string indexFile = "benchmark.idx";

    const int NUM_RECORDS = 100000;

    cout << "Creando "
         << NUM_RECORDS
         << " registros...\n";

    createTestTable(dbFile, NUM_RECORDS);

    cout << "Construyendo Hash Index...\n";

    buildIndex(dbFile, indexFile);

    string key = to_string(NUM_RECORDS);

    cout << "\nClave buscada: "
         << key << endl;

    cout << "Registros: "
         << NUM_RECORDS << "\n\n";


    // -----------------------------------------------------
    // FULL SCAN
    // -----------------------------------------------------

    auto startFullScan =
        high_resolution_clock::now();

    vector<string> resultFullScan =
        fullScan(dbFile, key);

    auto endFullScan =
        high_resolution_clock::now();

    auto fullScanTime =
        duration_cast<microseconds>(
            endFullScan - startFullScan
        ).count();


    // -----------------------------------------------------
    // HASH INDEX
    // -----------------------------------------------------

    auto startIndex =
        high_resolution_clock::now();

    vector<string> resultIndex =
        indexSearch(
            dbFile,
            indexFile,
            key
        );

    auto endIndex =
        high_resolution_clock::now();

    auto indexTime =
        duration_cast<microseconds>(
            endIndex - startIndex
        ).count();


    // -----------------------------------------------------
    // RESULTADOS
    // -----------------------------------------------------

    cout << "========== RESULTADOS ==========\n";

    cout << "Full Scan: "
         << fullScanTime
         << " us\n";

    cout << "Hash Index: "
         << indexTime
         << " us\n";

    if (indexTime > 0)
    {
        double speedup =
            static_cast<double>(fullScanTime)
            / indexTime;

        cout << "Speedup: "
             << speedup
             << "x\n";
    }

    cout << "\nRegistro encontrado:\n";

    if (!resultIndex.empty())
    {
        for (const auto& value : resultIndex)
            cout << value << " | ";

        cout << endl;
    }
    else
    {
        cout << "No encontrado\n";
    }

    return 0;
}

/*
1. Crear benchmark.db
        ↓
2. Insertar 100.000 registros directamente
        ↓
3. Recorrer benchmark.db UNA vez
        ↓
4. Construir HashIndex
        ↓
5. Guardar benchmark.idx UNA vez
        ↓
6. Medir Full Scan
        ↓
7. Medir Hash Index
*/