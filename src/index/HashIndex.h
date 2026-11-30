#ifndef HASHINDEX_H
#define HASHINDEX_H
#pragma once

#include<string>
#include<unordered_map>
#include<fstream> //Esta librería me permite utilizar streampos

using namespace std;

class HashIndex//Esta clase no sabe nada de tablas, solo claves y posiciones
{
    unordered_map<string, streampos> map;
public:
    //Carga el índice desde un archivo
    void load(const string& filename);

    //Guarda el índice en un archivo
    void save(const string& filename);

    //Inserta una nueva clave con su offset
    void insert(const string& key, streampos offset);

    //Verifica si la clave existe
    bool contains(const string& key) const;

    //Devuelve el offset asociado a una clave
    streampos find(const string& key) const;

    // Elimina todo el índice de memoria
    void clear();

};

#endif