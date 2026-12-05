#!/usr/bin/env python3
"""把 output.json 里的 stats_richi_target_* 打印成 markdown 表格。

用法：python tool/print_richi_target_table.py output/output.json

数值为百分数，保留 2 位并省略 %；标准误用 Agresti-Coull 估计，按
SE>0.5 / >1 / >2 分别标 * / ** / ***（k=0 时不会退化成 0）。
"""
import json
import math
import sys

GROUPS = ["non_suji_5", "non_suji_4", "non_suji_3", "non_suji_2", "non_suji_1",
          "half_suji_5a", "half_suji_4a", "half_suji_4b",
          "suji_3", "suji_2", "suji_1", "double_suji_5", "double_suji_4"]
CN = {"non_suji_5": "无筋5", "non_suji_4": "无筋4", "non_suji_3": "无筋3",
      "non_suji_2": "无筋2", "non_suji_1": "无筋1", "half_suji_5a": "半筋5A",
      "half_suji_4a": "半筋4A", "half_suji_4b": "半筋4B", "suji_3": "筋3",
      "suji_2": "筋2", "suji_1": "筋1", "double_suji_5": "两筋5",
      "double_suji_4": "两筋4"}

ORDER = ["3>1", "4>1", "5>1", "0>1", "4>2", "5>2", "0>2", "6>2",
         "4>3", "5>3", "0>3", "6>3", "7>3", "1>3", "1>4", "2>4", "3>4",
         "1>5", "2>5", "3>5", "1>0", "2>0", "3>0", "2>6", "3>6", "3>7"]
OUTER = [("2", "1", "non_suji_1"), ("2", "1", "suji_1"),
         ("3", "1", "non_suji_1"), ("3", "1", "suji_1"),
         ("3", "2", "non_suji_2"), ("3", "2", "suji_2"),
         ("4", "2", "non_suji_2"), ("4", "2", "suji_2"),
         ("4", "3", "non_suji_3"), ("4", "3", "suji_3"),
         ("5", "1", "non_suji_1"), ("5", "1", "suji_1"),
         ("0", "1", "non_suji_1"), ("0", "1", "suji_1"),
         ("5", "3", "non_suji_3"), ("5", "3", "suji_3"),
         ("0", "3", "non_suji_3"), ("0", "3", "suji_3"),
         ("5", "4", "non_suji_4"), ("5", "4", "half_suji_4a"),
         ("5", "4", "half_suji_4b"), ("5", "4", "double_suji_4"),
         ("0", "4", "non_suji_4"), ("0", "4", "half_suji_4a"),
         ("0", "4", "half_suji_4b"), ("0", "4", "double_suji_4")]
DECLS = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0"]
URA_PAIRS = [("5", "1", 2, 3), ("0", "1", 2, 3), ("6", "2", 3, 4), ("7", "3", 4, 5)]
CONDS = ["1", "2", "3", "4", "5", "0", "6", "7", "8", "9", "all"]


def se_pp(n, k):
    if n == 0:
        return 0.0
    p = (k + 0.5) / (n + 1.0)
    return 100.0 * math.sqrt(p * (1 - p) / n)


def cell(stat):
    if not stat:
        return ""
    n, k = stat["denominator"], stat["numerator"]
    if n == 0:
        return ""
    se = se_pp(n, k)
    mark = "***" if se > 2 else "**" if se > 1 else "*" if se > 0.5 else ""
    return "%.2f%s" % (100.0 * k / n, mark)


def row(keys):
    return "| " + " | ".join(keys) + " |"


def main(path):
    data = {e["name"]: e["value"] for e in json.load(open(path, encoding="utf-8"))}
    raw = data["stats_richi_target_raw"]
    order = data["stats_richi_target_order"]
    outer = data["stats_richi_target_outer"]
    decl = data["stats_richi_target_round_declare"]

    print("数值为 %，保留 2 位；* SE>0.5，** SE>1，*** SE>2；空 = 与断言矛盾。\n")

    print("## raw：原始听率\n")
    print(row(["组", "分母", "分子", "听率"]))
    print(row(["---"] * 4))
    for g in GROUPS:
        v = raw[g]
        print("| %s | %d | %d | %s |" % (CN[g], v["denominator"], v["numerator"], cell(v)))

    print("\n## order：行 = 先X后Y，列 = 断言组（首行“全体”为 raw 基线）\n")
    head = ["先X后Y"] + [CN[g] for g in GROUPS]
    print(row(head))
    print(row(["---"] * len(head)))
    print(row(["**全体**"] + [cell(raw[g]) for g in GROUPS]))
    for pair in ORDER:
        print(row([pair.replace(">", "→")] + [cell(order.get("%s|%s" % (pair, g))) for g in GROUPS]))

    print("\n## outer：行 = 打过X / 目标·口径，列 = X 的切出巡目（“无X”= 从未打出）\n")
    head = ["打过X", "目标·口径", "无X"] + [str(t) for t in range(1, 9)]
    print(row(head))
    print(row(["---"] * len(head)))
    for x, t, g in OUTER:
        base = "%s>%s|%s" % (x, t, g)
        cells = [cell(outer.get(base + "|none"))] + [cell(outer.get("%s|t%d" % (base, i))) for i in range(1, 9)]
        print(row([x, "%s·%s" % (t, CN[g])] + cells))

    print("\n## round_declare：行 = 宣言牌，列 = 断言组（首行“全体”为 raw 基线）\n")
    print(row(["宣言牌"] + [CN[g] for g in GROUPS]))
    print(row(["---"] * (len(GROUPS) + 1)))
    print(row(["**全体**"] + [cell(raw[g]) for g in GROUPS]))
    for d in DECLS:
        print(row([d] + [cell(decl.get("decl%s|%s" % (d, g))) for g in GROUPS]))

    ura = data["stats_richi_target_ura"]
    print("\n## ura：里筋（20 种：4 对 × 5 口径）\n")
    print("A/B = 目标牌 +1/+2（5→1、0→1 为 2/3；6→2 为 3/4；7→3 为 4/5）；早巡 = 立直宣言前。\n")
    print(row(["对", "口径", "分母", "分子", "听率"]))
    print(row(["---"] * 5))
    for x, t, a, b in URA_PAIRS:
        base = "ura_%s>%s" % (x, t)
        for cat, lab in (("pure", "纯里筋"), ("noAB", "未打%d/%d" % (a, b)),
                         ("cutA", "打过%d" % a), ("cutB", "打过%d" % b), ("all", "全体")):
            v = ura.get("%s|%s" % (base, cat))
            if not v:
                print("| %s→%s | %s |  |  |  |" % (x, t, lab))
            else:
                print("| %s→%s | %s | %d | %d | %s |" % (x, t, lab, v["denominator"], v["numerator"], cell(v)))

    cond = data["stats_richi_target_condition"]
    print("\n## condition：打过 X 前提下的 raw 听率（11 × 13）\n")
    print("行 = 打过的牌（0=赤5，all=全体即 raw）；空 = 与目标牌断言矛盾。\n")
    print(row(["打过X"] + [CN[g] for g in GROUPS]))
    print(row(["---"] * (len(GROUPS) + 1)))
    for c in CONDS:
        cells = [cell(cond.get("cond_%s|%s" % (c, g))) for g in GROUPS]
        print(row(["全体" if c == "all" else c] + cells))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "output/output.json")
