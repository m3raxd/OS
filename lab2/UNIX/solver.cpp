#include "solver.hpp"

// Решаем уравнение a*x² + b*x + c = 0. Арифметику выполняют рабочие.
bool solve(double a, double b, double c, Execute execute) {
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
    // Операции b², a*c и 2*a независимы. Один исполнитель умножения выполнит их по очереди.
    Job first[] = {make_job('*', b, b), make_job('*', a, c),
                   make_job('*', 2, a)};
    // Получаем результаты всех трёх заданий.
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
bool read_coefficients(double &a, double &b, double &c) {
    std::puts("Enter a b c for a*x^2 + b*x + c = 0:");
    if (std::scanf("%lf %lf %lf", &a, &b, &c) != 3 ||
        !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c)) {
        std::fputs("Invalid coefficients\n", stderr);
        return false;
    }
    return true;
}
