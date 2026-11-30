#pragma once
#include <string>
#include <vector>
#include "../index/HashIndex.h"


using namespace std;

class Table {
    public:
        Table(const string& name);

        //CREATE TABLE
        bool create(const vector<string>& columns);

        //CRUD básico
        bool insert(const vector<string>& values);
        vector<vector<string>> selectAll();
        vector<string> selectByKey(const string& key);
        void remove();
        void drop();  //Elimina físicamente los archivos de la tabla (.db y .idx)
        void rebuildIndex(); //Reconstruye el el .idx escaneando el .db (fuente de verdad)

        int getColumnIndex(const string& columnName);

    private:
        string name;
        string filePath;

        HashIndex hashIndex;

        bool validateRecord(const vector<string>& values) const;
};