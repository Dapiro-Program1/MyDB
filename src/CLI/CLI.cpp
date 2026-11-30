#include "CLI.h"

#include <iostream>
#include<time.h>


using namespace std;

CLI::CLI() : salida(false) {}

//Muestra el mensaje de bienvenida
void CLI::WelcomeMessage(){
    cout<< "==============================\n";
    cout<< "   MOTOR SQL en c++ INICIADO  \n";
    cout<< "==============================\n";
    cout<< "Escriba un comando SQL o 'exit' para salir. \n\n";
}

//Lee el comando ingresado para el usuario
bool CLI::CommandReader(string &command){
    struct timespec tiempo = {2, 0};
    cout<<"SQL> ";
    getline(cin, command);
    inputBuffer = command;

    //Si el usuario escribe 'exit', se detiene el motor.
    if(command == "exit" || command == "EXIT" || command == "quit"){
        ExitMessage();
        salida = true;
        nanosleep(&tiempo, NULL);
        return false; //Termina el bucle prinicipal
    }

    //Guarda el comando en el historial
    if(!command.empty()){
        history.push_back(command);
    }

    return true; //Indica que se puede continuar
}

//Muestra el resultado de la operación
void CLI::DisplayResult(const string &result){
    cout<<result<<endl;
}

//Muestra mensaje de salida
void CLI::ExitMessage(){
    cout<<"\nCerrando el Motor SQL...\n";
    cout<<"Hasta pronto.\n";
    //salida = true;
}

//Devuleve si el usuario decide salir
bool CLI::ShouldExit() const {
    return salida;
}