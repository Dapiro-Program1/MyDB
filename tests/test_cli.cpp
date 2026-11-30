#include "catch.hpp"

#include "../include/CLI.h"
//#include "../src/CLI/CLI.cpp"

#include <sstream>
#include <iostream>

using namespace std;

// ----------------------------------------------------
// TEST 1: El CLI inicia con ShouldExit() == false
// ----------------------------------------------------
TEST_CASE("CLI starts with exit flag false", "[cli]") {
    CLI cli;
    REQUIRE(cli.ShouldExit() == false);
}


// ----------------------------------------------------
// TEST 2: DisplayResult imprime correctamente el texto
// ----------------------------------------------------
TEST_CASE("CLI displays result correctly", "[cli]") {
    CLI cli;

    // Redirigir cout a un stream temporal
    stringstream buffer;
    streambuf* oldCout = cout.rdbuf(buffer.rdbuf());

    cli.DisplayResult("Hola Motor SQL");

    // Restaurar cout
    cout.rdbuf(oldCout);

    REQUIRE(buffer.str() == "Hola Motor SQL\n");
}



// ----------------------------------------------------
// TEST 3: CommandReader detecta 'exit' y retorna false
// ----------------------------------------------------
TEST_CASE("CLI CommandReader detects exit command", "[cli]") {
    CLI cli;

    string input = "exit\n";
    stringstream fakeInput(input);

    // Redirigir cin
    streambuf* oldCin = cin.rdbuf(fakeInput.rdbuf());

    string command;
    bool result = cli.CommandReader(command);

    // Restaurar cin
    cin.rdbuf(oldCin);

    REQUIRE(result == false);             // porque el usuario escribió "exit"
    REQUIRE(cli.ShouldExit() == true);    // salida debe ser true después del exit
}