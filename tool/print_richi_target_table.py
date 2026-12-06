#!/usr/bin/env python3
"""把 output.json 里的 stats_richi_target_* 打印成 markdown 表格。

用法：python tool/print_richi_target_table.py output/output.json
      python tool/print_richi_target_table.py output/output.json --only ura \
          --ura-turn6 output/ura_turn6_all.json --output output/ura_tables_9_6.md

原始表数值为百分数，保留 2 位并省略 %；标准误用 Agresti-Coull 估计，按
SE>0.5 / >1 / >2 分别标 * / ** / ***（k=0 时不会退化成 0）。

wait_type 表：a=两面，b=三面，c=双碰，d=单骑A，e=单骑B，f=愚型，g=复合型；
每格为各类型 / 总样本的绝对听率，保留 1 位小数；有效但全 0 的格子填 0。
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
URA_PAIRS = [("5", "1", 2, 3), ("0", "1", 2, 3), ("6", "2", 3, 4), ("7", "3", 4, 5),
             ("8", "4", 5, 6)]
CONDS = ["1", "2", "3", "4", "5", "0", "6", "7", "8", "9", "all"]

WAIT_KEYS = ["two_sided", "three_sided", "shanpon", "tanki_a", "tanki_b", "bad", "composite"]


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


def wait_rate(stat):
    if not stat:
        return ""
    n = stat["denominator"]
    if n == 0:
        return "0"
    vals = [100.0 * stat[k] / n for k in WAIT_KEYS]
    if all(v == 0 for v in vals):
        return "0"
    return "/".join("%.1f" % v for v in vals)


def pooled_rate(stats):
    stats = [s for s in stats if s]
    return {"denominator": sum(s["denominator"] for s in stats),
            "numerator": sum(s["numerator"] for s in stats)}


def pooled_wait(stats):
    stats = [s for s in stats if s]
    out = {"denominator": sum(s["denominator"] for s in stats)}
    for key in WAIT_KEYS:
        out[key] = sum(s[key] for s in stats)
    return out


def row(keys):
    return "| " + " | ".join(keys) + " |"


def print_wait_table(title, head, rows):
    print("\n## " + title + "\n")
    print(row(head))
    print(row(["---"] * len(head)))
    for r in rows:
        print(row(r))


def ura_matrix_rows(ura):
    rows = []
    for x, t, _, _ in URA_PAIRS:
        base = "ura_%s>%s" % (x, t)
        vals = [ura.get("%s|%s" % (base, c)) for c in ("gap4", "noAB", "cutA", "cutB", "all")]
        n = vals[0]["denominator"] if vals[0] else ""
        rows.append(["%s→%s" % (x, t), ("{:,}".format(n) if n != "" else "")] +
                    [cell(v) for v in vals])
    return rows


def print_ura_matrix(ura, title):
    print("\n### " + title + "\n")
    print(row(["对", "n(间4里筋)", "间4里筋", "未打A/B", "打过A", "打过B", "全体"]))
    print(row(["---"] * 7))
    for r in ura_matrix_rows(ura):
        print(row(r))


def print_ura_wait_matrix(ura_w, title):
    print("\n### " + title + "\n")
    print("a=两面，b=三面，c=双碰，d=单骑A，e=单骑B，f=愚型，g=复合型；格内为七类绝对听率（%）。\n")
    print(row(["对", "间4里筋", "未打A/B", "打过A", "打过B", "全体"]))
    print(row(["---"] * 6))
    for x, t, _, _ in URA_PAIRS:
        base = "ura_%s>%s" % (x, t)
        print(row(["%s→%s" % (x, t)] +
                  [wait_rate(ura_w.get("%s|%s" % (base, c))) for c in ("gap4", "noAB", "cutA", "cutB", "all")]))


def print_ura(data, data_turn6=None):
    ura = data.get("stats_richi_target_ura")
    ura_w = data.get("stats_richi_target_ura_wait_type")
    if not ura:
        print("no stats_richi_target_ura in json")
        return
    print("\n## ura：里筋（行 = 对，列 = 口径）\n")
    note = ("A/B = 目标牌 +1/+2（5→1、0→1 为 2/3；6→2 为 3/4；7→3 为 4/5；8→4 为 5/6）；"
            "早巡 = 立直宣言前；n = 间4里筋样本数")
    if data_turn6:
        note += "；第 9 巡为常规口径，第 6 巡为对照"
    print(note + "。\n")
    print_ura_matrix(ura, "第 9 巡")
    if ura_w:
        print_ura_wait_matrix(ura_w, "ura_wait_type·第 9 巡")
    if data_turn6:
        u6 = data_turn6.get("stats_richi_target_ura")
        u6w = data_turn6.get("stats_richi_target_ura_wait_type")
        if u6:
            print_ura_matrix(u6, "第 6 巡")
        if u6w:
            print_ura_wait_matrix(u6w, "ura_wait_type·第 6 巡")


def main(path, only=None, ura_turn6=None):
    data = {e["name"]: e["value"] for e in json.load(open(path, encoding="utf-8"))}
    data6 = None
    if ura_turn6:
        data6 = {e["name"]: e["value"] for e in json.load(open(ura_turn6, encoding="utf-8"))}
    if only == "ura":
        print_ura(data, data6)
        return
    raw = data["stats_richi_target_raw"]
    order = data["stats_richi_target_order"]
    outer = data["stats_richi_target_outer"]
    decl = data["stats_richi_target_round_declare"]
    cond = data["stats_richi_target_condition"]

    raw_w = data.get("stats_richi_target_raw_wait_type")
    order_w = data.get("stats_richi_target_order_wait_type")
    outer_w = data.get("stats_richi_target_outer_wait_type")
    decl_w = data.get("stats_richi_target_round_declare_wait_type")
    cond_w = data.get("stats_richi_target_condition_wait_type")

    print("原始表数值为 %，保留 2 位；* SE>0.5，** SE>1，*** SE>2；空 = 与断言矛盾。\n")
    print("wait_type 表：a=两面，b=三面，c=双碰，d=单骑A，e=单骑B，f=愚型，g=复合型；"
          "每格为各类型 / 总样本的绝对听率（%），保留 1 位。\n")

    # ---------- raw ----------
    print("## raw：原始听率\n")
    print(row(["组", "分母", "分子", "听率"]))
    print(row(["---"] * 4))
    for g in GROUPS:
        v = raw[g]
        print("| %s | %d | %d | %s |" % (CN[g], v["denominator"], v["numerator"], cell(v)))

    if raw_w:
        print_wait_table("raw_wait_type：raw 的七类绝对听率（%）", ["组", "a/b/c/d/e/f/g"],
                         [[CN[g], wait_rate(raw_w.get(g))] for g in GROUPS])

    # ---------- order ----------
    print("\n## order：行 = 先X后Y，列 = 断言组（首行“全体”为 raw 基线）\n")
    head = ["先X后Y"] + [CN[g] for g in GROUPS]
    print(row(head))
    print(row(["---"] * len(head)))
    print(row(["**全体**"] + [cell(raw[g]) for g in GROUPS]))
    for pair in ORDER:
        print(row([pair.replace(">", "→")] + [cell(order.get("%s|%s" % (pair, g))) for g in GROUPS]))

    if order_w:
        rows = [["**全体**"] + [wait_rate(raw_w.get(g)) for g in GROUPS]]
        for pair in ORDER:
            rows.append([pair.replace(">", "→")] + [wait_rate(order_w.get("%s|%s" % (pair, g))) for g in GROUPS])
        print_wait_table("order_wait_type：order 的七类绝对听率（%）", head, rows)

    # ---------- outer ----------
    print("\n## outer：行 = 打过X / 目标·口径，列 = X 的切出巡目（“无X”= 从未打出，“全巡”= 第 1–8 巡合并）\n")
    head = ["打过X", "目标·口径", "无X", "全巡"] + [str(t) for t in range(1, 9)]
    print(row(head))
    print(row(["---"] * len(head)))
    for x, t, g in OUTER:
        base = "%s>%s|%s" % (x, t, g)
        t_stats = [outer.get("%s|t%d" % (base, i)) for i in range(1, 9)]
        cells = [cell(outer.get(base + "|none")), cell(pooled_rate(t_stats))] + \
                [cell(outer.get("%s|t%d" % (base, i))) for i in range(1, 9)]
        print(row([x, "%s·%s" % (t, CN[g])] + cells))

    if outer_w:
        rows = []
        for x, t, g in OUTER:
            base = "%s>%s|%s" % (x, t, g)
            t_stats = [outer_w.get("%s|t%d" % (base, i)) for i in range(1, 9)]
            pooled = pooled_wait(t_stats)
            cells = [wait_rate(outer_w.get(base + "|none")),
                     wait_rate(pooled) if pooled["denominator"] > 0 else ""] + \
                    [wait_rate(outer_w.get("%s|t%d" % (base, i))) for i in range(1, 9)]
            rows.append([x, "%s·%s" % (t, CN[g])] + cells)
        print_wait_table("outer_wait_type：outer 的七类绝对听率（%）", head, rows)

    # ---------- round_declare ----------
    print("\n## round_declare：行 = 宣言牌，列 = 断言组（首行“全体”为 raw 基线）\n")
    print(row(["宣言牌"] + [CN[g] for g in GROUPS]))
    print(row(["---"] * (len(GROUPS) + 1)))
    print(row(["**全体**"] + [cell(raw[g]) for g in GROUPS]))
    for d in DECLS:
        print(row([d] + [cell(decl.get("decl%s|%s" % (d, g))) for g in GROUPS]))

    if decl_w:
        rows = [["**全体**"] + [wait_rate(raw_w.get(g)) for g in GROUPS]]
        for d in DECLS:
            rows.append([d] + [wait_rate(decl_w.get("decl%s|%s" % (d, g))) for g in GROUPS])
        print_wait_table("round_declare_wait_type：declare 的七类绝对听率（%）",
                         ["宣言牌"] + [CN[g] for g in GROUPS], rows)

    # ---------- ura ----------
    print_ura(data, data6)

    # ---------- condition ----------
    print("\n## condition：打过 X 前提下的 raw 听率（11 × 13）\n")
    print("行 = 打过的牌（0=赤5，all=全体即 raw）；空 = 与目标牌断言矛盾。\n")
    print(row(["打过X"] + [CN[g] for g in GROUPS]))
    print(row(["---"] * (len(GROUPS) + 1)))
    for c in CONDS:
        print(row(["全体" if c == "all" else c] +
                  [cell(cond.get("cond_%s|%s" % (c, g))) for g in GROUPS]))

    if cond_w:
        rows = []
        for c in CONDS:
            rows.append(["全体" if c == "all" else c] +
                        [wait_rate(cond_w.get("cond_%s|%s" % (c, g))) for g in GROUPS])
        print_wait_table("condition_wait_type：condition 的七类绝对听率（%）",
                         ["打过X"] + [CN[g] for g in GROUPS], rows)


if __name__ == "__main__":
    argv = sys.argv[1:]
    only = None
    out = None
    turn6 = None
    if "--only" in argv:
        pos = argv.index("--only")
        only = argv[pos + 1] if pos + 1 < len(argv) else None
        del argv[pos:pos + 2]
    if "--output" in argv:
        pos = argv.index("--output")
        out = argv[pos + 1] if pos + 1 < len(argv) else None
        del argv[pos:pos + 2]
    if "--ura-turn6" in argv:
        pos = argv.index("--ura-turn6")
        turn6 = argv[pos + 1] if pos + 1 < len(argv) else None
        del argv[pos:pos + 2]
    if out:
        sys.stdout = open(out, "w", encoding="utf-8", newline="\n")
    main(argv[0] if argv else "output/output.json", only, turn6)
