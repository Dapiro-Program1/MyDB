#ifndef WAL_H
#define WAL_H

#include <string>
#include <fstream>
#include <vector>
#include <mutex>  // std::mutex y std::lock_guard

using namespace std;

class WAL{
    private:
        string filePath;
        ofstream logFile;
        int nextOperationId;
        mutex mtx;  // Mutex para proteger el estado mutable del WAL: logFile y nextOperationId.

    public:
        WAL(const string& path = "storage/wal.log");
        ~WAL();

        int append(const string& operation);
        void flush();
        vector<string> recover();
        void commit(int operationId);
        void clear();
};

#endif