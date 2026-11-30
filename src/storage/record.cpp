#include "record.h"

#include <sstream>
#include <cstring>

using namespace std;

//------------------------------------------------------
// Constructores
//------------------------------------------------------
record::record(){
    header.length = sizeof(recordHeader);
    header.flags = static_cast<uint8_t>(recordFlag::ACTIVE);
    header.reserved = 0;
}

record::record(const vector<string>& fields):fields(fields){
    header.flags = static_cast<uint8_t>(recordFlag::ACTIVE);
    header.reserved = 0;

    auto data = serializeData();
    header.length = sizeof(recordHeader) + data.size();
}

//------------------------------------------------------
// Escritura binaria
//------------------------------------------------------
void record::write(ostream& out) const{
    auto data = serializeData();
    
    recordHeader tmpHeader = header;
    tmpHeader.length = sizeof(recordHeader) + data.size();

    out.write(reinterpret_cast<const char*>(&tmpHeader), sizeof(recordHeader));
    out.write(data.data(), data.size());
}

//------------------------------------------------------
// Lectura binaria
//------------------------------------------------------
bool record::read(istream& in){
    if(!in.read(reinterpret_cast<char*>(&header), sizeof(recordHeader))){
        return false;
    }

    if(header.length < sizeof(recordHeader)){
        return false;
    }

    uint32_t dataSize = header.length - sizeof(recordHeader);
    vector<char> buffer(dataSize);

    if(!in.read(buffer.data(), dataSize)){
        return false;
    }

    deserializeData(buffer);
    return true;
}

//------------------------------------------------------
// Estado
//------------------------------------------------------
bool record::isDeleted() const{
    return header.flags & static_cast<uint8_t>(recordFlag::DELETED);
}

void record::markDeleted(){
    header.flags = static_cast<uint8_t>(recordFlag::DELETED);
}

//------------------------------------------------------
// Información
//------------------------------------------------------
uint32_t record::size() const{
    return header.length;
}

const vector<string>& record::getFields() const{
    return fields;
}


//------------------------------------------------------
// Serialización de datos
//------------------------------------------------------
vector<char> record::serializeData() const{
    ostringstream oss(ios::binary);

    for(size_t i = 0; i < fields.size(); i++){
        uint32_t len = fields[i].size();
        oss.write(reinterpret_cast<const char*>(&len), sizeof(uint32_t));
        oss.write(fields[i].data(), len);
    }

    string str = oss.str();
    return vector<char>(str.begin(), str.end());
}

//------------------------------------------------------
// Deserialización de datos
//------------------------------------------------------
void record::deserializeData(const vector<char>& buffer){
    fields.clear();

    istringstream iss(
        string(buffer.begin(), buffer.end()),
        ios::binary
    );

    while(iss.peek() != EOF){
        uint32_t len = 0;
        iss.read(reinterpret_cast<char*>(&len), sizeof(uint32_t));

        if(len == 0 || iss.fail()) break;

        string value(len, '\0');
        iss.read(&value[0], len);

        fields.push_back(value);
    }
}