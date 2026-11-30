#include "parser.h"
#include "ast.h"
#include<sstream>
#include<algorithm>
#include<iostream>
#include<cctype>

using namespace std;

parser::parser(executor& exec) : Executor(exec) {}//El Executor es un parámetro proveniente de parser.h y se guarda como referencia, se creará en el archivo main.cpp

//Busca una palabra clave como palabra completa (rodeada de espacios o de los extremos),
//para no confundirla con un nombre de tabla o columna que la contenga.
static size_t findKeyword(const string& upperText, const string& keyword, size_t from = 0){
    size_t pos = upperText.find(keyword, from);

    while(pos != string::npos){
        size_t end = pos + keyword.size();
        bool startOk = (pos == 0) || isspace(static_cast<unsigned char>(upperText[pos - 1]));
        bool endOk = (end >= upperText.size()) || isspace(static_cast<unsigned char>(upperText[end])) || upperText[end] == '(';

        if(startOk && endOk) return pos;

        pos = upperText.find(keyword, pos + 1);
    }

    return string::npos;
}


//------------------------------------------------------
// Método principal execute()
//------------------------------------------------------
void parser::execute(const string& inputQuery) {
    string query = trim(inputQuery);

    if (query.empty())
        return;

    if (query.back() == ';')
        query.pop_back();

    string upperQuery = toUpper(query);

    
    if (upperQuery.find("CREATE TABLE") == 0)
        parseCreate(query);

    else if (upperQuery.find("INSERT INTO") == 0)
        parseInsert(query);

    else if (upperQuery.find("SELECT") == 0)
        parseSelect(query);

    else if (upperQuery.find("DELETE FROM") == 0)
        parseDelete(query);

    else if (upperQuery.find("DROP TABLE") == 0)
        parseDrop(query);

    else
        cout << "Comando no reconocido\n";
}

//------------------------------------------------------
// Implementaciones adaptadas
//------------------------------------------------------
//Create Table CREATE TABLE users (id, name)
void parser::parseCreate(const string& query){
    size_t tablePos = toUpper(query).find("TABLE") + 6;
    size_t parenStart = query.find("(");

    string tableName = trim(query.substr(tablePos, parenStart - tablePos));

    size_t parenEnd = query.find(")");
    string columnStr = query.substr(parenStart + 1, parenEnd - parenStart -1);

    vector<string> columns;
    stringstream ss(columnStr);
    string col;

    while (getline(ss, col,',')){
        columns.push_back(trim(col));
    }

    //Executor.createTable(tableName, columns);Executor que es parámetro proveniente de parser.h
    ASTNode* ast = new ASTNode();
    ast->type = CREATE;
    ast->tableName = tableName;
    ast->columns = columns;

    Executor.execute(ast);//Esto junto el ASTnode es lo que se encargará de ejecutar las funciones
}

//Insert Into
void parser::parseInsert(const string& query){
    size_t intoPos = toUpper(query).find("INTO") + 5;
    size_t valuesPos = findKeyword(toUpper(query), "VALUES");

    string tableName = trim(query.substr(intoPos, valuesPos - intoPos));

    size_t parenStart = query.find("(", valuesPos);
    size_t parenEnd = query.find(")", parenStart);

    string valuesStr = query.substr(parenStart + 1, parenEnd - parenStart - 1);

    vector<string> values;
    stringstream ss(valuesStr);
    string val;

    while(getline(ss, val, ',')){
        values.push_back(trim(val));
    }

    //Executor.insert(tableName, values);
    ASTNode* ast = new ASTNode();
    ast->type = INSERT;
    ast->tableName = tableName;
    ast->values = values;

    Executor.execute(ast);
}


//select
void parser::parseSelect(const string& query){
    size_t fromPos = toUpper(query).find("FROM") + 5;
    size_t wherePos = findKeyword(toUpper(query), "WHERE", fromPos);
    string tableName;

    if (wherePos != string::npos) {
        tableName = trim(query.substr(fromPos, wherePos - fromPos));
    } else {
        tableName = trim(query.substr(fromPos));
    }

    ASTNode* ast = new ASTNode();
    ast->type = SELECT;
    ast->tableName = tableName;

    // Procesar WHERE si existe
    if (wherePos != string::npos) {
        ast->hasWhere = true;

        string condition = trim(query.substr(wherePos + 5));

        stringstream ss(condition);
        string column, equalSign, value;

        ss >> column >> equalSign >> value;

        ast->whereColumn = trim(column);
        ast->whereValue = trim(value);
    } else {
        ast->hasWhere = false;
    }

    Executor.execute(ast);
}

//Delete
void parser::parseDelete(const string& query){
    size_t fromPos = toUpper(query).find("FROM") + 5;
    string tableName = trim(query.substr(fromPos));

    //Executor.deleteAll(tableName);
    ASTNode* ast = new ASTNode();
    ast->type = DELETE;
    ast->tableName = tableName;

    Executor.execute(ast);
}

//Drop table
void parser::parseDrop(const string& query){
    size_t tablePos = toUpper(query).find("TABLE") + 6;
    string tableName = trim(query.substr(tablePos));

    //Executor.dropTable(tableName);
    ASTNode* ast = new ASTNode();
    ast->type = DROP;
    ast->tableName = tableName;
    
    Executor.execute(ast);
}

//trim
string parser::trim(const string& str){
    size_t start = str.find_first_not_of(" \t\n\r");
    size_t end = str.find_last_not_of(" \t\n\r");
    
    if(start == string::npos)
        return "";

    return str.substr(start, end - start + 1);//Esto substrae la subcadena del string str y su forma significa substr(posicion_inicial, longitud)
    //start es el índice donde comienxza la subcadena
    //end - start + 1 es la cantidad de caracteres que se quieren extraer
}

//toUpper
string parser::toUpper(const string& str){
    string result = str;
    
    transform(result.begin(), result.end(), result.begin(), ::toupper);

    return result;
}

//Funciones del AST
/*ASTNode* parser::parse(const string& query) {
    string upperQuery = toUpper(query);

    if (upperQuery.find("CREATE TABLE") == 0)
        return parseCreate(query);

    else if (upperQuery.find("INSERT INTO") == 0)
        return parseInsert(query);

    else if (upperQuery.find("SELECT") == 0)
        return parseSelect(query);

    else if (upperQuery.find("DELETE FROM") == 0)
        return parseDelete(query);

    else if (upperQuery.find("DROP TABLE") == 0)
        return parseDrop(query);

    return nullptr;
}*/