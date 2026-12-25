"""Сводка по отдельным сценам. Запуск из корня проекта через python3 tools/frames.py файл.csv."""
import argparse
import csv
from collections import defaultdict
from math import isfinite


def summarize(path, warmup, duration):
    groups = defaultdict(list)
    elapsed = defaultdict(float)
    peak = 0.0
    with open(path, encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            key = row["scene"], row["map"], row["cap"], row["actors"]
            ms = float(row["frame_ms"])
            if not isfinite(ms) or ms <= 0:
                raise ValueError(f"Недопустимое время кадра {row['frame']}")
            start = elapsed[key]
            elapsed[key] += ms
            if row["peak_rss_mib"]:
                peak = max(peak, float(row["peak_rss_mib"]))
            if start >= warmup and (not duration or start < warmup + duration):
                groups[key].append(ms)
    print(path, "Пиковая память процесса (МиБ)", peak or "нет данных")
    if not groups:
        raise ValueError("Нет кадров после прогрева")
    for (scene, arena, cap, actors), times in groups.items():
        times.sort()
        n = len(times)
        print(f"{scene} {arena} | лимит {cap} | целей/ботов {actors} | {n} кадров "
              f"за {sum(times)/1000:.2f} с | {1000*n/sum(times):.1f} FPS | "
              f"P95 {times[(95*n-1)//100]:.2f} | P99 {times[(99*n-1)//100]:.2f} | "
              f"макс. {times[-1]:.2f} мс | >16,67 {sum(t>16.67 for t in times)} | "
              f">33,33 {sum(t>33.33 for t in times)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+")
    parser.add_argument("--warmup", type=float, default=0, help="прогрев каждой сцены в секундах")
    parser.add_argument("--duration", type=float, default=0, help="длительность замера в секундах")
    args = parser.parse_args()
    for filename in args.files:
        try:
            summarize(filename, args.warmup*1000, args.duration*1000)
        except (KeyError, ValueError, OSError, TypeError) as error:
            parser.error(f"{filename} — {error}")
