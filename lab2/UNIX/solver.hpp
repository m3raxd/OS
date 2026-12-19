#pragma once
#include <cmath>
#include <cstdio>

// Количество отдельных программ-исполнителей.
constexpr int WORKERS = 5;
// Индекс исполнителя закреплён за одной операцией.
constexpr char OP_CODES[WORKERS] = {'+', '-', '/', '*', 's'};

inline int operation_index(char op) {
    for (int i = 0; i < WORKERS; ++i)
        if (OP_CODES[i] == op) return i;
    return -1;
}
// Задание содержит операцию, аргументы, результат и номер исполнителя.
struct Job {
    // Символ операции: +, -, *, / или s для квадратного корня.
    char op;
    // x и y — аргументы, value — вычисленный результат.
    double x, y, value;
    // ok показывает успех вычисления, slot указывает место задания в пакете.
    int ok, slot;
    // PID процесса или ID потока, выполнившего задание.
    long long worker;
};

// Создаём задание с заданной операцией и аргументами.
inline Job make_job(char op, double x, double y = 0) {
    Job j{};
    j.op = op; j.x = x; j.y = y;
    return j;
}

// Тип функции, которая передаёт пакет заданий исполнителям и получает результаты.
using Execute = bool (*)(Job *, int);

bool solve(double a, double b, double c, Execute execute);
bool read_coefficients(double &a, double &b, double &c);
