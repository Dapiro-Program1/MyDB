#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <string>
#include <fstream>
#include <cstdint>
#include <cstring>
#include <mutex>      // std::mutex y std::lock_guard

using namespace std;

//Tamaño de la página
constexpr uint32_t PAGE_SIZE = 4096;

//Cabecera del archivo .db(página 0)
struct FileHeader {
    uint32_t totalPages; //Cantidad total de páginas
    uint32_t schemaOffset; //Reserva de espacio
};

//Clase FileManager
class FileManager{
    public:
    FileManager();
    ~FileManager();

    bool create(const string& path);
    bool open(const string& path);

    bool readPage(uint32_t pageNumber, char* buffer);
    bool writePage(uint32_t pageNumber, const char* buffer);

    uint32_t allocatePage();

    private:
    fstream file;
    string filename;
    FileHeader header;

    // Protege TODO el estado compartido: file (incluido su cursor), header y filename.
    // Es un mutex simple (no shared_mutex) porque hasta readPage() modifica el cursor
    mutex mtx;

    // REGLA: loadHeader() y saveHeader() NO toman el lock. Siempre se llaman desde métodos públicos que ya tienen mtx. 
    // El mutex no es recursivo: si estos helpers olvieran a bloquearlo, habría deadlock.
    void loadHeader();
    void saveHeader();
};

#endif