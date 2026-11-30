#ifndef PARSER_H
#define PARSER_H

#include<string>
#include "../query/executor.h"

using namespace std;

class parser {
    public:
    parser(executor& Executor);//Esto lo utilizaré en parser.cpp
    void execute(const string& query);
    ASTNode* parse(const string& query);

    private:
    executor& Executor;

    void parseCreate(const string& query);
    void parseInsert(const string& query);
    void parseSelect(const string& query);
    void parseDelete(const string& query);
    void parseDrop(const string& query);

    string trim(const string& str);
    string toUpper(const string& str);
};

#endif