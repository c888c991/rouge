#!/usr/bin/env python3
"""合并流派独立 CSV。默认检查，--write 更新 UE 导入源。"""
import argparse
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TABLES = ("DT_Skill", "DT_RiskLine")


def merge_table(table, write):
    paths = sorted((ROOT / "Config/Skills").glob(f"*/{table}.csv"))
    if not paths:
        raise ValueError(f"{table}: 没有流派文件")
    fields = None
    rows = []
    ids = set()
    for path in paths:
        with path.open(encoding="utf-8-sig", newline="") as handle:
            reader = csv.DictReader(handle)
            if fields is None:
                fields = reader.fieldnames
            if reader.fieldnames != fields:
                raise ValueError(f"{path}: 表头不一致")
            for row in reader:
                if row["ArchetypeId"] != path.parent.name:
                    raise ValueError(f"{path}: 流派归属与目录不一致")
                if not row["RowName"] or row["RowName"] in ids:
                    raise ValueError(f"{path}: ID 为空或重复 {row['RowName']}")
                ids.add(row["RowName"])
                rows.append(row)
    output = ROOT / "Config/Data" / f"{table}.csv"
    if write:
        with output.open("w", encoding="utf-8", newline="") as handle:
            writer = csv.DictWriter(handle, fieldnames=fields, lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    print(f"{table}: {len(paths)} 个流派文件，{len(rows)} 行")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    try:
        for table in TABLES:
            merge_table(table, args.write)
    except (ValueError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
