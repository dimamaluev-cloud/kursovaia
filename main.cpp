// main.cpp — главная программа (участник 2: запускает все эксперименты).
//
// Перебирает 3 лимита попыток (1, 2, 3) и 3 вероятности потери (5%, 20%, 40%) —
// всего 9 сочетаний. Для каждого запускает 100 независимых экспериментов
// по 10 000 сообщений (движок из engine.h) и усредняет результаты.
// Выводит таблицу в консоль и сохраняет те же данные в results.csv
// (этот файл берёт участник 4 для построения графиков).
//
// Запуск:  ./sim            — случайный seed
//          ./sim 12345      — фиксированный seed (результаты воспроизводимы)

#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "engine.h"

// ---------- параметры задания ----------
const int MESSAGES_PER_EXPERIMENT = 10000;  // сообщений в одном эксперименте
const int EXPERIMENTS_PER_COMBO = 100;      // независимых экспериментов на каждое сочетание
const std::vector<int> ATTEMPT_LIMITS = {1, 2, 3};
const std::vector<double> LOSS_PROBS = {0.05, 0.20, 0.40};
const std::string CSV_FILE = "results.csv";

// Усреднённый результат одного сочетания (лимит попыток, вероятность потери).
struct ComboResult {
    int limit;               // лимит попыток
    double lossPercent;      // вероятность потери одной попытки, %
    double deliveryPercent;  // доля доставленных сообщений, %
    double avgAttempts;      // среднее число попыток на одно сообщение
    double totalEnergy;      // суммарный расход энергии за эксперимент (в среднем)
};

// ---------- вспомогательные функции для таблицы ----------

// Длина строки в символах (а не в байтах), чтобы кириллица выравнивалась правильно.
static size_t utf8Len(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}

static std::string padLeft(const std::string& s, size_t width) {
    size_t len = utf8Len(s);
    return len >= width ? s : std::string(width - len, ' ') + s;
}

// Число -> строка с фиксированным числом знаков после запятой.
static std::string fmt(double value, int precision) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(precision) << value;
    return os.str();
}

static std::string line(const std::vector<size_t>& widths) {
    std::string s = "+";
    for (size_t w : widths) s += std::string(w + 2, '-') + "+";
    return s;
}

static void printRow(const std::vector<std::string>& cells, const std::vector<size_t>& widths) {
    std::cout << "|";
    for (size_t i = 0; i < cells.size(); ++i)
        std::cout << " " << padLeft(cells[i], widths[i]) << " |";
    std::cout << "\n";
}

// ---------- вывод таблицы и сохранение в CSV ----------

static void printTable(const std::vector<ComboResult>& results) {
    const std::vector<std::string> headers = {"Лимит попыток", "Потеря, %", "Доставлено, %",
                                              "Попыток/сообщ.", "Энергия, ед."};
    std::vector<size_t> widths;
    for (const auto& h : headers) widths.push_back(utf8Len(h));

    std::cout << "\n" << line(widths) << "\n";
    printRow(headers, widths);
    std::cout << line(widths) << "\n";
    for (const auto& r : results) {
        printRow({std::to_string(r.limit), fmt(r.lossPercent, 0), fmt(r.deliveryPercent, 2),
                  fmt(r.avgAttempts, 4), fmt(r.totalEnergy, 1)},
                 widths);
    }
    std::cout << line(widths) << "\n";
}

static bool saveCsv(const std::vector<ComboResult>& results, const std::string& path) {
    std::ofstream out(path);
    if (!out) return false;

    out << "limit,loss_percent,delivery_percent,avg_attempts,total_energy\n";
    for (const auto& r : results) {
        out << r.limit << "," << fmt(r.lossPercent, 0) << "," << fmt(r.deliveryPercent, 2) << ","
            << fmt(r.avgAttempts, 4) << "," << fmt(r.totalEnergy, 1) << "\n";
    }
    return static_cast<bool>(out);
}

// ---------- главная программа ----------

int main(int argc, char* argv[]) {
    // Один генератор на всю программу: исходы всех попыток независимы друг от друга.
    std::uint32_t seed = std::random_device{}();
    if (argc > 1) seed = static_cast<std::uint32_t>(std::stoul(argv[1]));
    std::mt19937 rng(seed);

    std::cout << "Моделирование надёжности беспроводной передачи данных (вариант 9)\n";
    std::cout << "Сообщений в эксперименте: " << MESSAGES_PER_EXPERIMENT
              << ", экспериментов на сочетание: " << EXPERIMENTS_PER_COMBO << "\n";
    std::cout << "Seed генератора: " << seed << "\n";

    std::vector<ComboResult> results;

    for (double p : LOSS_PROBS) {
        for (int limit : ATTEMPT_LIMITS) {
            RandomChannel channel(p, rng);  // канал с потерями p (движок участника 1)

            double sumDelivery = 0.0, sumAttempts = 0.0, sumEnergy = 0.0;
            for (int e = 0; e < EXPERIMENTS_PER_COMBO; ++e) {
                ExperimentResult er = runExperiment(channel, limit, MESSAGES_PER_EXPERIMENT);
                sumDelivery += er.deliveryRate;
                sumAttempts += er.avgAttempts;
                sumEnergy += static_cast<double>(er.totalEnergy);
            }

            ComboResult cr;
            cr.limit = limit;
            cr.lossPercent = p * 100.0;
            cr.deliveryPercent = sumDelivery / EXPERIMENTS_PER_COMBO * 100.0;
            cr.avgAttempts = sumAttempts / EXPERIMENTS_PER_COMBO;
            cr.totalEnergy = sumEnergy / EXPERIMENTS_PER_COMBO;
            results.push_back(cr);
        }
    }

    printTable(results);

    if (!saveCsv(results, CSV_FILE)) {
        std::cerr << "\nОшибка: не удалось записать файл " << CSV_FILE << "\n";
        return 1;
    }
    std::cout << "\nРезультаты сохранены в файл " << CSV_FILE << "\n";
    return 0;
}
