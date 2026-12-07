#include <filesystem>
#include <iostream>
#include <string>

#include "parser/parser.h"
#include "query/executor.h"

using namespace std;

int main(){
    try{
        filesystem::create_directories("storage");   //El WAL vive en storage/wal.log

        executor Executor;
        Executor.recoverWAL();   //Reaplica lo que quedó pendiente de la sesión anterior

        parser Parser(Executor);
        string input;

        while(true){
            cout << "MyDB > ";

            if(!getline(cin, input) || input == "exit")
                break;

            Parser.execute(input);
        }

        Executor.recoverWAL();   //Al salir: deja el WAL vacío
    }
    catch(const exception& e){
        cerr << "Error fatal: " << e.what() << endl;
        return 1;
    }

    return 0;
}