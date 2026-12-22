// engine.h
// Участник 1: «движок» моделирования надёжности беспроводной передачи.
// Вариант 9. Используется участниками 2 (эксперименты) и 3 (тесты).
#pragma once

#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

// ---------------------------------------------------------------------------
// Канал связи: источник исходов попыток.
// Один вызов attempt() = одна попытка отправки.
// Возвращает true, если сообщение доставлено, и false, если потеряно.
// Благодаря этому интерфейсу случайные исходы можно подменить заранее
// заданными (ScriptedChannel) - это нужно участнику 3 для проверки.
// ---------------------------------------------------------------------------
class Channel {
public:
    virtual ~Channel() = default;
    virtual bool attempt() = 0;
};

// ---------------------------------------------------------------------------
// 1. «Бросок кубика» для одной попытки.
// lossProb - вероятность потери (0.05, 0.20 или 0.40).
// true = доставлено, false = потеряно.
// ---------------------------------------------------------------------------
inline bool rollAttempt(double lossProb, std::mt19937& rng) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(rng) >= lossProb;  // потеря, если выпало число < lossProb
}

// Случайный канал: каждая попытка независимо теряется с вероятностью lossProb.
class RandomChannel : public Channel {
public:
    RandomChannel(double lossProb, std::mt19937& rng)
        : lossProb_(lossProb), rng_(rng) {
        if (lossProb < 0.0 || lossProb > 1.0)
            throw std::invalid_argument("lossProb должна быть в диапазоне [0, 1]");
    }
    bool attempt() override { return rollAttempt(lossProb_, rng_); }

private:
    double lossProb_;
    std::mt19937& rng_;
};

// Канал с заранее заданными исходами (для тестов).
// outcomes[i] == true  -> i-я попытка успешна,
// outcomes[i] == false -> i-я попытка потеряна.
// Исходы выдаются по порядку, сквозным списком по всем сообщениям.
class ScriptedChannel : public Channel {
public:
    explicit ScriptedChannel(std::vector<bool> outcomes)
        : outcomes_(std::move(outcomes)) {}

    bool attempt() override {
        if (pos_ >= outcomes_.size())
            throw std::out_of_range("ScriptedChannel: заданные исходы закончились");
        return outcomes_[pos_++];
    }
    std::size_t used() const { return pos_; }  // сколько исходов уже выдано

private:
    std::vector<bool> outcomes_;
    std::size_t pos_ = 0;
};

// ---------------------------------------------------------------------------
// 2. Отправка одного сообщения.
// Первая попытка выполняется всегда. Если не удалась - повторяем,
// пока сообщение не доставлено или не исчерпан лимит попыток.
// ---------------------------------------------------------------------------
struct MessageResult {
    bool delivered;  // доставлено ли сообщение
    int attempts;    // сколько попыток потрачено
};

inline MessageResult sendMessage(Channel& channel, int maxAttempts) {
    if (maxAttempts < 1)
        throw std::invalid_argument("maxAttempts должен быть >= 1");

    int attempts = 0;
    while (attempts < maxAttempts) {
        ++attempts;
        if (channel.attempt())
            return {true, attempts};
    }
    return {false, attempts};  // лимит исчерпан, доставить не удалось
}

// ---------------------------------------------------------------------------
// 3. Один эксперимент: передача numMessages сообщений.
// Энергия: 1 попытка = 1 условная единица (независимо от результата).
// ---------------------------------------------------------------------------
struct ExperimentResult {
    int totalMessages;        // сколько сообщений отправлено
    int deliveredCount;       // сколько доставлено
    long long totalAttempts;  // всего попыток
    double deliveryRate;      // доля доставленных, от 0 до 1
    double avgAttempts;       // среднее число попыток на сообщение
    long long totalEnergy;    // суммарная энергия (= totalAttempts)
};

inline ExperimentResult runExperiment(Channel& channel, int maxAttempts,
                                      int numMessages = 10000) {
    if (numMessages < 1)
        throw std::invalid_argument("numMessages должен быть >= 1");

    int delivered = 0;
    long long attempts = 0;

    for (int i = 0; i < numMessages; ++i) {
        MessageResult r = sendMessage(channel, maxAttempts);
        if (r.delivered) ++delivered;
        attempts += r.attempts;
    }

    ExperimentResult res;
    res.totalMessages  = numMessages;
    res.deliveredCount = delivered;
    res.totalAttempts  = attempts;
    res.deliveryRate   = static_cast<double>(delivered) / numMessages;
    res.avgAttempts    = static_cast<double>(attempts) / numMessages;
    res.totalEnergy    = attempts;  // 1 попытка = 1 единица энергии
    return res;
}
