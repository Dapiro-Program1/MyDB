#ifndef CLI_H
#define CLI_H


#include <string>
#include <vector>
#include <iostream>
#include <bits/stdc++.h>

using namespace std;


class CLI{
    private: 
    string inputBuffer; //Guarda el comando que escribe el usuario
    vector<string> history;//Crea el historial de comando ejecutados
    bool salida; //Indicará que el usuario quiere salir del motor

    public:
    CLI(); //Constructor
    void WelcomeMessage(); //Mensaje inicial
    bool CommandReader(string &command); //Lee el comando ingresado
    void DisplayResult(const string &result); //Muestra resultados
    void ExitMessage(); //Mensaje de salida
    bool ShouldExit() const; //Mensaje que regresará al usuario en caso de que quiera salir.
};

#endif