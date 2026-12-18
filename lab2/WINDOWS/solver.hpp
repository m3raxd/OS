#pragma once
#include <cmath>
#include <cstdio>

// Количество постоянных рабочих процессов или потоков.
constexpr int WORKERS = 3;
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

// Исполнитель вычисляет одну операцию и записывает результат в задание.
inline void calculate(Job &j) {
    j.ok = 1;
    switch (j.op) {
        case '+': j.value = j.x + j.y; break;
        case '-': j.value = j.x - j.y; break;
        case '*': j.value = j.x * j.y; break;
        case '/':
            if (j.y == 0) { j.ok = 0; break; }
            j.value = j.x / j.y; break;
        case 's':
            if (j.x < 0) { j.ok = 0; break; }
            j.value = std::sqrt(j.x); break;
        default: j.ok = 0;
    }
    // Бесконечность и NaN считаем ошибкой вычисления.
    if (!std::isfinite(j.value)) j.ok = 0;
}

// Тип функции, которая передаёт пакет заданий исполнителям и получает результаты.
using Execute = bool (*)(Job *, int);

// Решаем уравнение a*x² + b*x + c = 0. Арифметику выполняют рабочие.
inline bool solve(double a, double b, double c, Execute execute) {
    // При a = 0 уравнение становится линейным или постоянным.
    if (a == 0) {
        if (b == 0) {
            std::puts(c == 0 ? "Infinite solutions" : "No solutions");
            return true;
        }
        // Для линейного уравнения вычисляем x = -c / b.
        Job j = make_job('/', -c, b);
        if (!execute(&j, 1)) return false;
        std::printf("Linear root: x = %.12g\n", j.value);
        return true;
    }
    // Независимые операции b², a*c и 2*a можно отправить одновременно.
    Job first[] = {make_job('*', b, b), make_job('*', a, c),
                   make_job('*', 2, a)};
    // Ждём результаты всех трёх заданий.
    if (!execute(first, 3)) return false;
    // Вычисляем 4*a*c для дискриминанта.
    Job four = make_job('*', 4, first[1].value);
    if (!execute(&four, 1)) return false;
    // Вычисляем D = b² - 4*a*c.
    Job disc = make_job('-', first[0].value, four.value);
    if (!execute(&disc, 1)) return false;
    double d = disc.value;
    std::printf("D = %.12g\n", d);
    // Находим квадратный корень из модуля дискриминанта.
    Job root = make_job('s', std::fabs(d));
    if (!execute(&root, 1)) return false;
    // При отрицательном D корни комплексные.
    if (d < 0) {
        Job parts[] = {make_job('/', -b, first[2].value),
                       make_job('/', root.value, std::fabs(first[2].value))};
        if (!execute(parts, 2)) return false;
        std::printf("x1 = %.12g + %.12gi\nx2 = %.12g - %.12gi\n",
                    parts[0].value, parts[1].value, parts[0].value, parts[1].value);
        return true;
    }
    // Для вещественных корней вычисляем числители -b ± sqrt(D).
    Job nums[] = {make_job('+', -b, root.value), make_job('-', -b, root.value)};
    if (!execute(nums, 2)) return false;
    // Делим числители на ранее вычисленное 2*a.
    Job roots[] = {make_job('/', nums[0].value, first[2].value),
                   make_job('/', nums[1].value, first[2].value)};
    if (!execute(roots, 2)) return false;
    std::printf("x1 = %.12g\nx2 = %.12g\n", roots[0].value, roots[1].value);
    return true;
}

// Читаем три конечных числа из стандартного ввода.
inline bool read_coefficients(double &a, double &b, double &c) {
    std::puts("Enter a b c for a*x^2 + b*x + c = 0:");
    if (std::scanf("%lf %lf %lf", &a, &b, &c) != 3 ||
        !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) {
        std::fputs("Invalid coefficients\n", stderr);
        return false;
    }
    return true;
}
