#include <iostream>
#include "parser/parser.h"
#include "query/executor.h"
#include <string>
#include <fstream>
#include <sstream>
#include <bits/stdc++.h>
#include "../include/CLI.h"

using namespace std;


int main(){
    /*CLI cli;
    cli.WelcomeMessage();

    string command;

    while (!cli.ShouldExit()){
        if(!cli.CommandReader(command))
        break;

        //Aquí más adelante se llamará al Parser, Executor, etc.
        cli.DisplayResult("Comando recibido: " + command);
    }*/
    executor Executor;

    Executor.recoverWAL();

    parser Parser(Executor);

    string input;

    while(true){
        cout<<"MyDB > ";

        if(!getline(cin, input))   //Fin de entrada (Ctrl+Z o tubería): salir sin bucle infinito
            break;

        if(input == "exit")
            break;

        Parser.execute(input);
    }

    try{
        Executor.recoverWAL();
    }catch(const exception& e){
        cerr << "No se pudo recuperar la base: " << e.what() << endl;
        return 1;
    }

    //cli.ExitMessage();
    return 0;
}