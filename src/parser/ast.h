// ast.h
#ifndef AST_H
#define AST_H

#include <string>
#include <vector>

using namespace std;

enum QueryType {
    CREATE,
    INSERT,
    SELECT,
    DELETE,
    DROP
};

struct ASTNode {
    QueryType type;
    string tableName;
    vector<string> columns;
    vector<string> values;
    //Estas tres variables se encargan de hacer funcionar la función where
    string whereColumn;
    string whereValue;
    bool hasWhere = false;
};

#endif