# 05. Взаимодействие объектов

[Навигация](README.md) · [Модель классов](03_Marketplace_UML.md) · [Алгоритм и проверка](06_Algorithm_Testing.md)

## Сценарий существующей C++-программы

Точка входа — `main()` в [marketplace_classes.cpp](../../marketplace_classes.cpp). Пользователь запускает программу без параметров. Клиенты, покупки и настройки двух моделей заданы в исходнике.

```mermaid
sequenceDiagram
    actor User as Пользователь
    participant Main as main()
    participant Demo as demonstrate_model()
    participant Rank as RankingService
    participant Model as ValuePredictor
    participant Client as Customer

    User->>Main: Запустить программу
    Main->>Main: Создать клиентов, покупки и две модели
    loop Для каждой выбранной модели
        Main->>Demo: demonstrate_model(model, customers)
        Demo->>Rank: Создать сервис со ссылкой на model
        Demo->>Rank: build_ranking(customers)
        loop Для каждого клиента
            Rank->>Model: predict(customer)
            Model->>Client: Получить показатели покупок
            Client-->>Model: Сумма, количество, давность
            Model-->>Rank: Формульная оценка
        end
        Rank->>Rank: Сортировка и назначение позиций
        Rank-->>Demo: vector RankingResult
        Demo-->>User: Название модели и рейтинг
    end
    Main->>Main: Проверить изменение данных и рассчитать экономику
    Main-->>User: Предупреждение, эффект и ROI
```

Статический тип параметра в `demonstrate_model()` — `const ValuePredictor&`. При обработке первой модели вызывается `SimpleValuePredictor::predict()`, второй — `RfmValuePredictor::predict()`. `RankingService` не переключает алгоритм через `if` по типу объекта: реализация выбирается виртуальным вызовом.

`RankingResult` переносит рассчитанные значения в функцию вывода. Сам сервис не печатает строки отчёта. Вызов `print_ranking()` выполняется в демонстрационной функции после построения рейтинга.

## Сценарий проектной версии ВКР

Следующая последовательность относится к [версии 2](03_Marketplace_UML.md). Она описывает планируемую работу; загрузки CSV, `FeatureBuilder` и регрессионной модели в текущем исполняемом примере ещё нет.

```mermaid
sequenceDiagram
    actor Analyst as Аналитик
    participant App as Код запуска сценария
    participant Features as FeatureBuilder
    participant Monitor as DriftMonitor
    participant Ranking as RankingService
    participant Predictor as ValuePredictor

    Analyst->>App: Выбрать дату расчёта и версию модели
    App->>App: Загрузить и проверить клиентов и покупки
    loop Для каждого клиента
        App->>Features: build(customer, as_of)
        Features-->>App: FeatureSnapshot
    end
    App->>Monitor: check(reference, current)
    Monitor-->>App: DriftReport
    alt Недостаточно данных
        App-->>Analyst: Контроль дрейфа недоступен
    else Обнаружены изменения
        App-->>Analyst: Предупреждение и признаки с изменениями
    else Существенных изменений не обнаружено
        App-->>Analyst: Результат проверки
    end
    App->>Ranking: build(snapshots)
    loop Для каждого среза
        Ranking->>Predictor: predict(snapshot)
        Predictor-->>Ranking: ValuePrediction
    end
    Ranking-->>App: Рейтинг клиентов
    App-->>Analyst: Сохранить рейтинг и отчёт мониторинга
```

Проверка качества входных данных предшествует прогнозу: неверная дата, повторная покупка или несовместимая схема признаков должны быть обработаны до построения рейтинга. Предупреждение о дрейфе сохраняется в отчёте; оно не является автоматическим запретом расчёта или командой переобучения. Решение о применении рейтинга принимает аналитик.

## Экономическая оценка выполняется позже

Денежный результат кампании нельзя получить одновременно с прогнозом. Сначала проводится кампания и завершается согласованный период наблюдения, затем собираются два `CampaignResult`: для стратегии с моделью и для контрольной стратегии. После этого `EconomicEvaluator::compare()` рассчитывает дополнительный результат с учётом затрат.

## Кто управляет сценарием

| Участник | Ответственность |
|---|---|
| Аналитик | Выбирает дату, модель и условия применения рейтинга |
| Код запуска | Создаёт объекты и связывает этапы; отдельный класс ради этого пока не требуется |
| `FeatureBuilder` | Превращает историю в признаки на выбранный момент |
| `ValuePredictor` | Возвращает прогноз в согласованном формате |
| `RankingService` | Упорядочивает прогнозы и назначает позиции |
| `DriftMonitor` | Возвращает результат сравнения данных |
| `EconomicEvaluator` | Сравнивает фактические результаты двух стратегий |

Наличие одного общего сценария не означает, что загрузку, обучение, прогноз и отчёт нужно объединять в один класс.
