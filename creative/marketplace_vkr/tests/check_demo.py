"""Проверка вывода существующей учебной C++-программы без внешних пакетов."""

import re
import subprocess
import sys
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_ranking(output, title, expected):
    require(output.count(title) == 1, f"Не найден единственный раздел: {title}")
    section = output.split(title, 1)[1].split("\n\n", 1)[0]
    rows = re.findall(
        r"^(\d+)\. (.+?) \(ID: (\d+)\) — (\d+\.\d{2})$",
        section,
        re.MULTILINE,
    )
    require(rows == expected, f"Неверный порядок или оценки в разделе {title}")
    print(f"OK: {title}")


def main():
    if len(sys.argv) != 2:
        print("Использование: python3 check_demo.py <путь к программе>", file=sys.stderr)
        return 2

    executable = Path(sys.argv[1]).resolve()
    try:
        require(executable.is_file(), f"Нет исполняемого файла: {executable}")
        result = subprocess.run(
            [str(executable)], capture_output=True, text=True, encoding="utf-8", timeout=10
        )
        require(result.returncode == 0, f"Код завершения: {result.returncode}")
        output = result.stdout.replace("\r\n", "\n")
        check_ranking(output, "Простая модель:", [
            ("1", "Вера", "3", "4555.00"),
            ("2", "Анна", "1", "4455.00"),
            ("3", "Борис", "2", "1135.00"),
        ])
        check_ranking(output, "RFM-модель:", [
            ("1", "Вера", "3", "4140.00"),
            ("2", "Анна", "1", "3975.00"),
            ("3", "Борис", "2", "750.00"),
        ])
        lines = set(output.splitlines())
        require("Изменение среднего чека: 49.79%" in lines, "Неверная величина изменения")
        require("Дрейф данных: обнаружен" in lines, "Нет ожидаемого предупреждения")
        print("OK: мониторинг")
        require("Чистый экономический эффект: 20000.00 руб." in lines, "Неверный эффект")
        require("ROI: 57.14%" in lines, "Неверный ROI")
        print("OK: экономика")
        return 0
    except (OSError, ValueError, UnicodeError, subprocess.TimeoutExpired) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
