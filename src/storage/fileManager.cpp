#include "fileManager.h"
#include <iostream>

using namespace std;

//Las funciones que no llevan lock_guard son loadHeader, saveHeader, el constructor y el destructor.

//------------------------------------------------------
// Constructor/Destructor
//------------------------------------------------------

FileManager::FileManager() {}//Esto hace referencia a una función que esta en el archivo fileManager.h

FileManager::~FileManager(){
    if(file.is_open()){
        file.close();
    }
}

//------------------------------------------------------
// Crear un archivo .db nuevo
//------------------------------------------------------

bool FileManager::create(const string& path){
    // lock_guard (RAII): toma el lock aquí y lo libera al salir, incluso por
    // un return anticipado. create() tiene varios "return false" y con RAII
    // no hay que recordar liberar el lock en cada uno.
    lock_guard<mutex> lock(mtx);


    //Crea un archivo vacío
    ofstream newFile(path, ios::binary);
    if(!newFile.is_open()) return false;
    newFile.close();

    //Abre el archivo con lectura/escritura
    file.open(path, ios::in | ios::out | ios::binary);
    if(!file.is_open()) return false;

    filename = path;

    //Inicializa el header
    header.totalPages = 1; //Solo existe página 0
    header.schemaOffset = sizeof(FileHeader); //reservado

    //Crea buffer vacío para la página 0
    char buffer[PAGE_SIZE];
    memset(buffer, 0, PAGE_SIZE);

    //Copia el header al buffer
    memcpy(buffer, &header, sizeof(FileHeader));

    //Escribe la página 0
    file.seekp(0);
    file.write(buffer, PAGE_SIZE);
    file.flush();

    return true;
}

//------------------------------------------------------
// Abrir un archivo existente
//------------------------------------------------------

bool FileManager::open(const string& path){
    // El lock cubre la secuencia completa: comprobar totalPages -> seekg -> read.
    // Si se soltara entre el seek y el read, otro hilo movería el cursor.
    lock_guard<mutex> lock(mtx);

    
    file.open(path, ios::in | ios::out | ios::binary);
    if(!file.is_open()) return false;

    filename = path;

    loadHeader();

    //Archivo vacío o truncado: la lectura de la cabecera falló
    if(!file.good() || header.totalPages < 1){
        file.close();
        file.clear();
        return false;
    }

    return true;
}

//------------------------------------------------------
// Leer una página del archivo
//------------------------------------------------------

bool FileManager::readPage(uint32_t pageNumber, char* buffer){
    // El lock cubre la secuencia completa: comprobar totalPages -> seekg -> read.
    // Si se soltara entre el seek y el read, otro hilo movería el cursor.
    lock_guard<mutex> lock(mtx);


    if (!file.is_open()) return false;
    if (pageNumber >= header.totalPages) return false;

    streampos pos = pageNumber * PAGE_SIZE;

    file.seekg(pos);
    file.read(buffer, PAGE_SIZE);

    return file.good();
}

//------------------------------------------------------
// Escribir una página en el archivo
//------------------------------------------------------

bool FileManager::writePage(uint32_t pageNumber, const char* buffer){
    lock_guard<mutex> lock(mtx);   //seekp + write deben ser atómicos
    
    if(pageNumber == 0) return false;//La página 0 es la cabecera: solo la escribe el FileManager   
    if(!file.is_open()) return false;
    if(pageNumber >= header.totalPages) return false;

    streampos pos = pageNumber * PAGE_SIZE;

    file.seekp(pos);
    file.write(buffer, PAGE_SIZE);
    file.flush();

    return file.good();
}

//------------------------------------------------------
// Crear una página nueva y devolver su número
//------------------------------------------------------

uint32_t FileManager::allocatePage(){
    // header.totalPages++ es lectura+escritura: sin lock, dos hilos obtendrían el
    // mismo número de página y escribirían encima uno del otro.
    lock_guard<mutex> lock(mtx);

    if(!file.is_open()) return -1;

    uint32_t newPage = header.totalPages;
    header.totalPages++;

    saveHeader();

    //Página nueva vacía 
    char emptyPage[PAGE_SIZE];
    memset(emptyPage, 0, PAGE_SIZE);

    file.seekp(newPage * PAGE_SIZE);
    file.write(emptyPage, PAGE_SIZE);
    file.flush();

    return newPage;
}

//------------------------------------------------------
// Cargar la cabecera desde página 0
//------------------------------------------------------

void FileManager::loadHeader(){
    char buffer[PAGE_SIZE];
    file.seekg(0);
    file.read(buffer, PAGE_SIZE);

    memcpy(&header, buffer, sizeof(FileHeader));
}

//------------------------------------------------------
// Guardar cabecera en página 0
//------------------------------------------------------

void FileManager::saveHeader(){
    char buffer[PAGE_SIZE];
    memset(buffer, 0, PAGE_SIZE);

    memcpy(buffer, &header, sizeof(FileHeader));

    file.seekp(0);
    file.write(buffer, PAGE_SIZE);
    file.flush();
}