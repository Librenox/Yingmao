#!/usr/bin/env python3
"""Построение диаграмм скорости по benchmarks.json."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def load_benchmarks(path: Path) -> list[dict]:
    if not path.is_file():
        raise FileNotFoundError(f"Файл замеров не найден: {path}")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"Некорректный JSON в {path}: {exc}") from exc
    if not isinstance(data, list):
        raise ValueError("Ожидался JSON-массив объектов.")
    result = []
    for index, row in enumerate(data):
        if not isinstance(row, dict):
            print(f"Предупреждение: элемент {index} пропущен (не объект).", file=sys.stderr)
            continue
        try:
            model = str(row["model"])
            device = str(row["device"])
            value = float(row["tok_s"])
            kind = str(row["kind"]).lower()
        except (KeyError, TypeError, ValueError):
            print(f"Предупреждение: элемент {index} пропущен (неполные поля).", file=sys.stderr)
            continue
        if kind not in {"generate", "train"} or not np.isfinite(value) or value < 0:
            print(f"Предупреждение: элемент {index} пропущен (неверные данные).", file=sys.stderr)
            continue
        result.append({"model": model, "device": device, "tok_s": value, "kind": kind})
    if not result:
        raise ValueError("В benchmarks.json нет корректных записей.")
    return result


def plot_kind(data: list[dict], kind: str, output: Path, title: str) -> None:
    selected = [x for x in data if x["kind"] == kind]
    fig, ax = plt.subplots(figsize=(16, 7))
    if not selected:
        ax.text(0.5, 0.5, "Нет данных для построения", ha="center", va="center",
                transform=ax.transAxes)
        ax.set_axis_off()
    else:
        labels = [f'{x["model"]}\n{x["device"]}' for x in selected]
        values = [x["tok_s"] for x in selected]
        bars = ax.bar(np.arange(len(values)), values)
        ax.set_xticks(np.arange(len(labels)), labels, rotation=0)
        ax.set_ylabel("Скорость, ток/с")
        ax.grid(axis="y", alpha=0.25)
        ax.set_axisbelow(True)
        ax.bar_label(bars, labels=[f"{v:,.0f}".replace(",", " ") for v in values], padding=3)
    ax.set_title(title)
    fig.tight_layout()
    fig.savefig(output, dpi=100)
    plt.close(fig)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--benchmarks", type=Path, default=Path("benchmarks.json"),
                        help="JSON-файл с массивом замеров")
    parser.add_argument("--out-dir", type=Path, default=Path("docs/assets"),
                        help="Каталог для PNG-диаграмм")
    args = parser.parse_args()
    try:
        data = load_benchmarks(args.benchmarks)
        args.out_dir.mkdir(parents=True, exist_ok=True)
        speed = args.out_dir / "speed.png"
        train = args.out_dir / "train_speed.png"
        plot_kind(data, "generate", speed, "Скорость генерации")
        plot_kind(data, "train", train, "Скорость обучения")
    except (OSError, ValueError) as exc:
        print(f"Ошибка: {exc}", file=sys.stderr)
        return 1
    print(f"Готово: {speed} и {train}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
