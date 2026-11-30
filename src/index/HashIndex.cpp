#include "HashIndex.h"

static constexpr char SEPARATOR = '|';

void HashIndex::load(const string& filename){
    map.clear();
    ifstream f(filename);
    string line;

    while(getline(f, line)){
        //El offset es lo que va después del último espacio; la clave puede contener espacios
        size_t pos = line.rfind(' ');

        if(pos == string::npos || pos == 0){
            continue;   //Línea sin offset o sin clave: se ignora
        }

        try{
            map[line.substr(0, pos)] = streampos(stoll(line.substr(pos + 1)));
        }
        catch(const exception&){
            continue;   //Offset no numérico: línea corrupta, se ignora
        }
    }
}

void HashIndex::save(const string& filename){//Guarda el contenido del índice hash en un archivo de texto y retorna true si la operación fue exitosa y false si ocurrió un error.
    ofstream file(filename);

    for(auto& p:map) file<<p.first<<" "<<(long long)p.second<<"\n";
}

void HashIndex::insert(const string& key, streampos offset){//Agrega o actualiza una entrada(clave->offset)  
    map[key] = offset;
}

bool HashIndex::contains(const string& key) const{//Indica si una clave está indexada
    return map.count(key) > 0;
}

streampos HashIndex::find(const string& key) const{//Devuelve el offset asociado, si no existe, retorna streampos(-1)
    return map.at(key);
}

void HashIndex::clear(){//Vacía completamente el índice de memoria
    map.clear();
}