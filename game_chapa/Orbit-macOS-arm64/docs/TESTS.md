# Проверка сборки

Проверено в Linux x86-64 (Debian 13, g++ 14, SDL2 2.32.4, libsodium 1.0.18). Результат make test: 34 проверки PASS. Пути разработческих заголовков и библиотек заданы через параметры Make на этой машине. Использовались настоящий отдельный сервер, TCP и UDP через 127.0.0.1, временный SQLite-файл и SDL в режиме dummy. Ниже строки PASS из журнала последнего прогона.

```text
PASS shield blocks contact
PASS independent crystals
PASS no double pickup or repeated damage
PASS bounds
PASS time-out and points
PASS survival priority
PASS draw
PASS key agreement
PASS tamper and replay rejection
PASS channel separation
PASS stream fragment buffered until LF
PASS coalesced stream frames parsed in order
PASS duplicate TCP sequence closes stream
PASS out-of-order UDP snapshots ignored
PASS four encrypted registrations + UDP probe
PASS UTF-8 lobby chat
PASS two rooms
PASS PvP + spectator + bot in parallel
PASS room chat isolated
PASS server moves pilots over UDP and TCP-only fallback
PASS spectator input cannot control either pilot
PASS spectator exit
PASS real round completes and achievements saved
PASS bot match complete
PASS can create another room after results
PASS can watch waiting room
PASS second round starts and existing observer switches to play view
PASS early forfeit ends without modifying scores
PASS duplicate session rejected
PASS duplicate registration rejected
PASS SQLite plaintext check
PASS wrong password rejected
PASS profile survives restart
PASS real SDL client -> login -> lobby -> bot -> flight frame
```

Экраны доступа, лобби и боя проверены на кадрах, которые клиент отрисовал в SDL. Это не ручной тест клавиатуры, звука или мыши на физическом ПК. Для повторной проверки из корня проекта в Linux: make test. По пути из строки Isolated test DB and SDL captures останутся три BMP-кадра и временные данные тестового сервера.

Windows x64: кросс-сборка MinGW-w64 GCC 14.2 POSIX, SDL2 2.32.8, libsodium 1.0.20. Оба PE32+ собраны, проверена таблица импортов: SDL2.dll приложена, остальное — системные библиотеки. Нативного запуска Windows не было. Попытка запуска Wine не прошла инициализацию самой среды до запуска игры. Живой сеанс между двумя физическими ПК не проверялся. Масштабная нагрузка 60 одновременных соединений не проверялась.

### macOS (Apple Silicon)
 
Версия arm64 собрана на Linux с Zig 0.14.1 (Clang), целевая версия macOS 13.0. Сборка содержит официальный SDL2 2.32.8 framework и статически собранный libsodium 1.0.22. Проверены архитектура, записи LC_BUILD_VERSION и LC_CODE_SIGNATURE, ссылки на библиотеки и разрешение относительного пути к SDL в ZIP. Файл MAC.md содержит инструкции. Нативного прогона на Mac не было. MAC-TEST.command запускает три готовые тестовые программы и сценарий клиента; в исходниках эквивалент — make test. Workflow .github/workflows/test.yml предусмотрен для Linux x64 и macOS arm64, но не публиковался и не запускался.
 
### Очная проверка

1. Установите фокус на окно игры, проверьте WASD, стрелки и щит. Убедитесь, что клавиши в режиме чата не двигают корабль.
2. Запустите ещё один клиент и второй матч. Убедитесь, что чат не уходит в чужую комнату. Проверьте полноэкранный режим F11 и звук на своём устройстве.
3. Проверьте соединение из одной локальной сети реальных участников перед показом преподавателю. Для устойчивой работы избегайте гостевого Wi-Fi с изоляцией клиентов.
