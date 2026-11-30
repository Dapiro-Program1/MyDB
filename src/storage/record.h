#pragma once

#include<cstdint>
#include<vector>
#include<string>
#include<istream>
#include<ostream>

using namespace std;

//------------------------------------------------------
// Flags del record 
//------------------------------------------------------
enum class recordFlag : uint8_t{
    ACTIVE = 0x01,
    DELETED = 0x02
};

//------------------------------------------------------
// Header del record
//------------------------------------------------------
struct recordHeader{
    uint32_t length; //Tamaño total del record (header + data)
    uint8_t flags;
    uint8_t reserved;
};

//------------------------------------------------------
// Record (fila física)
//------------------------------------------------------
class record{
    public:
        record();
        record(const vector<string>& fields);

        //Serialización binaria
        void write(ostream& out) const;
        bool read(istream& in);

        //Estado
        bool isDeleted() const;
        void markDeleted();

        //info
        uint32_t size() const; //Devuelve el tamaño total del record en bytes, incluyendo header + datos.
        const vector<string>& getFields() const; //Devuelve los valores de la fila (las columnas) sin copiarlos. Se usa para que Table lea los datos del record de forma eficiente.

    private:
        recordHeader header;
        vector<string> fields; //Variable que se comparte al archivo record

        vector<char> serializeData() const;
        void deserializeData(const vector<char>& buffer);
};