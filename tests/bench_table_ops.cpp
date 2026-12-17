#include "../src/query/executor.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using Clock = chrono::steady_clock;

namespace {

double millis(Clock::time_point start) {
    return chrono::duration<double, milli>(Clock::now() - start).count();
}

template <typename F>
double withoutStdout(F operation) {
    ostringstream sink;
    streambuf* previous = cout.rdbuf(sink.rdbuf());
    try {
        const auto start = Clock::now();
        operation();
        const double elapsed = millis(start);
        cout.rdbuf(previous);
        return elapsed;
    } catch (...) {
        cout.rdbuf(previous);
        throw;
    }
}

void cleanup(const string& name) {
    remove((name + ".db").c_str());
    remove((name + ".idx").c_str());
    remove((name + ".wal").c_str());
}

size_t countLines(const string& path) {
    ifstream input(path);
    size_t lines = 0;
    string line;
    while (getline(input, line)) ++lines;
    return lines;
}

void writeTable(const string& name, int rows) {
    ofstream data(name + ".db", ios::trunc);
    ofstream index(name + ".idx", ios::trunc);
    data << "id,name\n";
    for (int i = 0; i < rows; ++i) {
        const auto offset = static_cast<long long>(data.tellp());
        data << i << ",user" << i << '\n';
        index << i << ' ' << offset << '\n';
    }
}

double timeDelete(int rows, int run) {
    const string name = "ops_delete_" + to_string(rows) + "_" + to_string(run);
    cleanup(name);
    writeTable(name, rows);
    double elapsed;
    {
        executor ex(name + ".wal");
        elapsed = withoutStdout([&] { ex.deleteAll(name); });
    }
    if (countLines(name + ".db") != 1)
        throw runtime_error("DELETE FROM did not leave only the header");
    cleanup(name);
    return elapsed;
}

double timeDrop(int rows, int run) {
    const string name = "ops_drop_" + to_string(rows) + "_" + to_string(run);
    cleanup(name);
    writeTable(name, rows);
    double elapsed;
    {
        executor ex(name + ".wal");
        elapsed = withoutStdout([&] { ex.dropTable(name); });
    }
    ifstream data(name + ".db");
    ifstream index(name + ".idx");
    if (data.good() || index.good())
        throw runtime_error("DROP TABLE left a table file behind");
    cleanup(name);
    return elapsed;
}

double timeRecovery(int rows, int pending, int run) {
    const string name = "ops_recovery_" + to_string(rows) + "_" +
                        to_string(pending) + "_" + to_string(run);
    cleanup(name);
    writeTable(name, rows);
    {
        ofstream wal(name + ".wal", ios::trunc);
        for (int i = 0; i < pending; ++i)
            wal << "BEGIN|" << i + 1 << "|INSERT|" << name << '|'
                << rows + i << "|new" << i << '\n';
    }

    double elapsed;
    {
        executor ex(name + ".wal");
        elapsed = withoutStdout([&] { ex.recoverWAL(); });
    }
    if (countLines(name + ".db") != static_cast<size_t>(rows + pending + 1))
        throw runtime_error("Recovery did not replay all pending inserts");
    cleanup(name);
    return elapsed;
}

template <typename F>
double average(int repetitions, F operation) {
    double total = 0;
    for (int i = 0; i < repetitions; ++i) total += operation(i);
    return total / repetitions;
}

}  // namespace

int main() {
    const vector<int> sizes{100, 10000, 100000};
    cout << fixed << setprecision(3);
    cout << "Executor operations; time excludes fixture creation, includes WAL and Table construction\n\n";
    cout << "| Rows N | DELETE FROM (ms, avg 10) | DROP TABLE (ms, avg 10) | Recovery, P=3 pending INSERTs (ms, avg 3) |\n";
    cout << "|---:|---:|---:|---:|\n";

    for (int rows : sizes) {
        const double deletion = average(10, [&](int i) { return timeDelete(rows, i); });
        const double drop = average(10, [&](int i) { return timeDrop(rows, i); });
        const double recovery = average(3, [&](int i) { return timeRecovery(rows, 3, i); });
        cout << "| " << rows << " | " << deletion << " | " << drop
             << " | " << recovery << " |\n";
    }
}
