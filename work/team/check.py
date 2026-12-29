"""Проверка комплекта доказательств для конкретной сборки демо. Python 3.11+."""
import argparse
import hashlib
import json
from pathlib import Path


VISUAL_FORMATS = {
    ".bmp", ".png", ".jpg", ".jpeg", ".gif", ".webp", ".avif", ".tif", ".tiff",
    ".mp4", ".avi", ".mov", ".mkv", ".webm", ".m4v",
}


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def text(row, key):
    value = row.get(key)
    require(isinstance(value, str) and value.strip(), f"Нет непустого поля {key}")
    return value.strip()


def unique_fields(pairs):
    obj = {}
    for key, value in pairs:
        require(key not in obj, f"Дважды задано поле {key}")
        obj[key] = value
    return obj


def load(path):
    obj = json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_fields)
    require(isinstance(obj, dict), f"{path.name} должен содержать объект")
    return obj


def by_id(data, field):
    rows = data.get(field)
    require(isinstance(rows, list) and rows, f"Нет списка {field}")
    result = {}
    for row in rows:
        require(isinstance(row, dict), f"Некорректная запись в {field}")
        key = text(row, "id")
        require(key not in result, f"Повтор {key} в {field}")
        result[key] = row
    return result


def check(plan, report, build):
    policy, qa = load(plan), load(report)
    criteria, results = by_id(policy, "criteria"), by_id(qa, "results")
    require(text(qa, "role") == "rc_tester", "Нет отчёта тестировщика")
    require(text(qa, "plan_sha256").lower() == sha256(plan), "Изменился план")
    require(build.is_file() and build.stat().st_size, "Нет сборки")
    require(text(qa, "build_sha256").lower() == sha256(build), "Другая сборка")
    methods = {text(item, "method") for item in criteria.values()}
    require({"demo", "visual"} <= methods, "В плане нужны запуск demo и наблюдение visual")
    missing, extra = criteria.keys() - results.keys(), results.keys() - criteria.keys()
    require(not missing and not extra,
            f"Нет результатов {sorted(missing)}, лишние ID {sorted(extra)}")

    folder = report.resolve().parent
    inputs = {path.resolve() for path in (plan, report, build)}
    for key, item in criteria.items():
        text(item, "source")
        text(item, "scenario")
        result = results[key]
        require(text(result, "method") == item["method"].strip(), f"{key} — другой метод")
        require(text(result, "status") == "PASS", f"{key} — нет PASS")
        text(result, "observed")
        proofs = result.get("evidence")
        require(isinstance(proofs, list) and proofs, f"{key} — нет доказательств")
        for name in proofs:
            require(isinstance(name, str) and name.strip() and not Path(name).anchor,
                    f"{key} — нужен относительный путь")
            path = (folder / name).resolve()
            require(path.is_relative_to(folder) and path not in inputs,
                    f"{key} — недопустимая ссылка {name}")
            require(path.is_file() and path.stat().st_size, f"{key} — нет файла или он пуст: {name}")
        if text(item, "method") == "visual":
            require(any(Path(name).suffix.lower() in VISUAL_FORMATS for name in proofs),
                    f"{key} — приложи просмотренный кадр или запись")

    require(qa.get("open") == [], "Проверь список открытых замечаний")
    require(text(qa, "verdict") == "APPROVED", "Нет одобрения тестировщика")
    return len(criteria)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("plan", "report", "build"):
        parser.add_argument(field, type=Path)
    args = parser.parse_args()
    try:
        count = check(args.plan, args.report, args.build)
    except (OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"Приёмка не подтверждена. {error}\n")
    print(f"Комплект проверен по {count} пунктам. Куратору нужно сверить содержание доказательств.")
