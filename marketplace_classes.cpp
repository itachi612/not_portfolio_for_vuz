#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================
// ЗАДАНИЕ 1. СОЗДАНИЕ КЛАССОВ И ОБЪЕКТОВ
// ============================================================

// Одна покупка клиента.
class Purchase {
private:
    double amount_;
    int days_ago_;

public:
    Purchase(double amount, int days_ago)
        : amount_(amount), days_ago_(days_ago) {
        if (amount <= 0 || days_ago < 0) {
            throw std::invalid_argument("Некорректные данные покупки");
        }
    }

    double get_amount() const {
        return amount_;
    }

    int get_days_ago() const {
        return days_ago_;
    }
};

// Клиент маркетплейса. Customer содержит несколько объектов Purchase.
class Customer {
private:
    int id_;
    std::string name_;
    std::vector<Purchase> purchases_;

public:
    Customer(int id, const std::string& name) : id_(id), name_(name) {
        if (id <= 0 || name.empty()) {
            throw std::invalid_argument("Некорректные данные клиента");
        }
    }

    void add_purchase(const Purchase& purchase) {
        purchases_.push_back(purchase);
    }

    int get_id() const {
        return id_;
    }

    const std::string& get_name() const {
        return name_;
    }

    int get_purchase_count() const {
        return static_cast<int>(purchases_.size());
    }

    double get_total_spent() const {
        double total = 0.0;
        for (const Purchase& purchase : purchases_) {
            total += purchase.get_amount();
        }
        return total;
    }

    double get_average_check() const {
        if (purchases_.empty()) {
            return 0.0;
        }
        return get_total_spent() / purchases_.size();
    }

    int get_days_since_last_purchase() const {
        if (purchases_.empty()) {
            return 365;
        }

        int minimum_days = purchases_[0].get_days_ago();
        for (const Purchase& purchase : purchases_) {
            minimum_days = std::min(minimum_days, purchase.get_days_ago());
        }
        return minimum_days;
    }
};

// ============================================================
// ЗАДАНИЯ 2 И 3. НАСЛЕДОВАНИЕ, АБСТРАКТНЫЙ КЛАСС
// И ПОЛИМОРФИЗМ
// ============================================================

// Абстрактный базовый класс. Создать объект ValuePredictor нельзя.
class ValuePredictor {
public:
    virtual ~ValuePredictor() = default;
    virtual double predict(const Customer& customer) const = 0;
    virtual std::string get_model_name() const = 0;
};

// Первый наследник: учитывает сумму и количество покупок.
class SimpleValuePredictor : public ValuePredictor {
private:
    double spending_weight_;
    double frequency_bonus_;

public:
    SimpleValuePredictor(double spending_weight, double frequency_bonus)
        : spending_weight_(spending_weight), frequency_bonus_(frequency_bonus) {
        if (spending_weight < 0 || frequency_bonus < 0) {
            throw std::invalid_argument("Коэффициенты модели не могут быть отрицательными");
        }
    }

    double predict(const Customer& customer) const override {
        return customer.get_total_spent() * spending_weight_
               + customer.get_purchase_count() * frequency_bonus_;
    }

    std::string get_model_name() const override {
        return "Простая модель";
    }
};

// Второй наследник: упрощённая RFM-модель.
// Она учитывает давность, частоту и сумму покупок.
class RfmValuePredictor : public ValuePredictor {
private:
    double frequency_bonus_;
    double recency_penalty_;

public:
    RfmValuePredictor(double frequency_bonus, double recency_penalty)
        : frequency_bonus_(frequency_bonus),
          recency_penalty_(recency_penalty) {
        if (frequency_bonus < 0 || recency_penalty < 0) {
            throw std::invalid_argument("Коэффициенты модели не могут быть отрицательными");
        }
    }

    double predict(const Customer& customer) const override {
        double value = customer.get_total_spent()
                       + customer.get_purchase_count() * frequency_bonus_
                       - customer.get_days_since_last_purchase() * recency_penalty_;
        return std::max(0.0, value);
    }

    std::string get_model_name() const override {
        return "RFM-модель";
    }
};

// Результат ранжирования одного клиента.
class RankingResult {
private:
    int customer_id_;
    std::string customer_name_;
    double predicted_value_;
    int position_;

public:
    RankingResult(int customer_id,
                  const std::string& customer_name,
                  double predicted_value)
        : customer_id_(customer_id),
          customer_name_(customer_name),
          predicted_value_(predicted_value),
          position_(0) {}

    void set_position(int position) {
        position_ = position;
    }

    int get_customer_id() const {
        return customer_id_;
    }

    const std::string& get_customer_name() const {
        return customer_name_;
    }

    double get_predicted_value() const {
        return predicted_value_;
    }

    int get_position() const {
        return position_;
    }
};

// Формирует рейтинг, но не знает, как именно устроена модель прогноза.
class RankingService {
private:
    const ValuePredictor& predictor_;

public:
    explicit RankingService(const ValuePredictor& predictor)
        : predictor_(predictor) {}

    std::vector<RankingResult> build_ranking(
        const std::vector<Customer>& customers) const {
        std::vector<RankingResult> ranking;

        for (const Customer& customer : customers) {
            ranking.emplace_back(
                customer.get_id(),
                customer.get_name(),
                predictor_.predict(customer)
            );
        }

        std::sort(
            ranking.begin(),
            ranking.end(),
            [](const RankingResult& left, const RankingResult& right) {
                return left.get_predicted_value() > right.get_predicted_value();
            }
        );

        for (std::size_t index = 0; index < ranking.size(); ++index) {
            ranking[index].set_position(static_cast<int>(index + 1));
        }

        return ranking;
    }
};

void print_ranking(const std::vector<RankingResult>& ranking);

// Демонстрация полиморфизма: функция принимает ссылку на базовый класс,
// но фактически может работать с любой дочерней моделью.
void demonstrate_model(const ValuePredictor& predictor,
                       const std::vector<Customer>& customers) {
    RankingService service(predictor);
    std::vector<RankingResult> ranking = service.build_ranking(customers);

    std::cout << "\n" << predictor.get_model_name() << ":\n";
    print_ranking(ranking);
}

// Результат проверки дрейфа данных.
class DriftReport {
private:
    double reference_average_;
    double current_average_;
    double relative_change_;
    bool drift_detected_;

public:
    DriftReport(double reference_average,
                double current_average,
                double relative_change,
                bool drift_detected)
        : reference_average_(reference_average),
          current_average_(current_average),
          relative_change_(relative_change),
          drift_detected_(drift_detected) {}

    double get_reference_average() const {
        return reference_average_;
    }

    double get_current_average() const {
        return current_average_;
    }

    double get_relative_change() const {
        return relative_change_;
    }

    bool is_drift_detected() const {
        return drift_detected_;
    }
};

// Сравнивает средний чек в эталонной и текущей выборках.
class DriftMonitor {
private:
    double threshold_;

    double calculate_average_check(
        const std::vector<Customer>& customers) const {
        if (customers.empty()) {
            return 0.0;
        }

        double total = 0.0;
        for (const Customer& customer : customers) {
            total += customer.get_average_check();
        }
        return total / customers.size();
    }

public:
    explicit DriftMonitor(double threshold) : threshold_(threshold) {
        if (threshold < 0 || threshold > 1) {
            throw std::invalid_argument("Порог дрейфа должен быть от 0 до 1");
        }
    }

    DriftReport check(const std::vector<Customer>& reference_data,
                      const std::vector<Customer>& current_data) const {
        double reference_average = calculate_average_check(reference_data);
        double current_average = calculate_average_check(current_data);

        if (reference_average == 0.0) {
            throw std::invalid_argument("Эталонные данные не содержат покупок");
        }

        double relative_change =
            std::abs(current_average - reference_average) / reference_average;

        return DriftReport(
            reference_average,
            current_average,
            relative_change,
            relative_change >= threshold_
        );
    }
};

// Рассчитывает экономический эффект использования рейтинга.
class EconomicEvaluator {
public:
    double calculate_net_effect(double additional_margin,
                                double campaign_cost,
                                double model_cost) const {
        return additional_margin - campaign_cost - model_cost;
    }

    double calculate_roi(double additional_margin,
                         double campaign_cost,
                         double model_cost) const {
        double total_cost = campaign_cost + model_cost;
        if (total_cost <= 0) {
            throw std::invalid_argument("Суммарные затраты должны быть положительными");
        }
        return calculate_net_effect(
                   additional_margin,
                   campaign_cost,
                   model_cost
               ) / total_cost * 100.0;
    }
};

void print_ranking(const std::vector<RankingResult>& ranking) {
    std::cout << "Рейтинг клиентов:\n";
    for (const RankingResult& result : ranking) {
        std::cout << result.get_position() << ". "
                  << result.get_customer_name()
                  << " (ID: " << result.get_customer_id() << ") — "
                  << std::fixed << std::setprecision(2)
                  << result.get_predicted_value() << '\n';
    }
}

int main() {
    try {
        // Создание объектов классов Customer и Purchase.
        Customer anna(1, "Анна");
        anna.add_purchase(Purchase(1500.0, 30));
        anna.add_purchase(Purchase(2200.0, 5));

        Customer boris(2, "Борис");
        boris.add_purchase(Purchase(900.0, 60));

        Customer vera(3, "Вера");
        vera.add_purchase(Purchase(1800.0, 20));
        vera.add_purchase(Purchase(1200.0, 10));
        vera.add_purchase(Purchase(700.0, 2));

        std::vector<Customer> customers = {anna, boris, vera};

        // Создание объектов дочерних классов.
        SimpleValuePredictor simple_model(1.15, 100.0);
        RfmValuePredictor rfm_model(150.0, 5.0);

        // Одна функция работает с двумя разными реализациями модели.
        demonstrate_model(simple_model, customers);
        demonstrate_model(rfm_model, customers);

        Customer current_anna(1, "Анна");
        current_anna.add_purchase(Purchase(800.0, 5));
        Customer current_boris(2, "Борис");
        current_boris.add_purchase(Purchase(500.0, 10));
        Customer current_vera(3, "Вера");
        current_vera.add_purchase(Purchase(700.0, 3));

        std::vector<Customer> current_data = {
            current_anna,
            current_boris,
            current_vera
        };

        DriftMonitor drift_monitor(0.20);
        DriftReport report = drift_monitor.check(customers, current_data);

        std::cout << "\nИзменение среднего чека: "
                  << report.get_relative_change() * 100.0 << "%\n";
        std::cout << "Дрейф данных: "
                  << (report.is_drift_detected() ? "обнаружен" : "не обнаружен")
                  << '\n';

        EconomicEvaluator evaluator;
        double net_effect = evaluator.calculate_net_effect(55000, 30000, 5000);
        double roi = evaluator.calculate_roi(55000, 30000, 5000);

        std::cout << "\nЧистый экономический эффект: "
                  << net_effect << " руб.\n";
        std::cout << "ROI: " << roi << "%\n";
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
