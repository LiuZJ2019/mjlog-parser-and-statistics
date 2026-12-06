/**
 * @file        mjlog_stats_algorithm_richi_target.cpp
 * @brief       立直目标牌（待牌）统计：原始/手顺/外侧/宣言牌
 * @copyright   Copyright (c) 2026, Hasaki. All rights reserved.
 * @license     MIT License (see LICENSE file for details)
 * @author      间宫羽咲sama (Hasaki)
 * @date        2026-12-04
 * @version     1.0.0
 * @details     四个入口共用同一套目标牌断言与采样流程（立直巡目固定 9 巡）
 */
#include "mjlog_stats_algorithm_richi_target.h"
#include "parser/mjlog_game.h"
#include "parser/mjlog_tenpai.h"


namespace Hasaki {

// ---------- 立直目标牌（待牌）筛选 ----------

namespace {

// 目标牌断言：立直前切牌不得含 forbid、必须含 must，且待牌包含 target，不区分赤5（赤5 视为 5）
struct TargetGroup {
    const char *name;
    vector<uint8_t> forbid;                 // 不得出现的牌，花色内 0-8
    vector<uint8_t> must;                   // 必须出现的牌，花色内 0-8
    uint8_t target;                         // 待牌必须包含这张，花色内 0-8
};

// 牌坐标：0-8（程序域） = 1-9（牌谱域），9（程序域） = 赤5（牌谱域）。
// 展开后 first/second/declaration 用 37 索引（0-33 普通牌，34-36 = 赤5m/5p/5s），
// 而 must_not_have/must_have/target 用 34 索引（赤5 并入 5）。
constexpr uint8_t AKA_HAI = 9;
constexpr uint8_t AKA_OFFSET = 34;
constexpr size_t SCENARIO_COUNT = 6;        // 3 花色 × 2 镜像
const TargetGroup g_target_groups[] = {
    {"non_suji_5",    {1, 4, 7}, {},     4},   // 无筋5：不包含 2,5,8
    {"non_suji_4",    {0, 3, 6}, {},     3},   // 无筋4：不包含 1,4,7
    {"non_suji_3",    {2, 5},    {},     2},   // 无筋3：不包含 3,6
    {"non_suji_2",    {1, 4},    {},     1},   // 无筋2：不包含 2,5
    {"non_suji_1",    {0, 3},    {},     0},   // 无筋1：不包含 1,4
    {"half_suji_5a",  {4, 7},    {1},    4},   // 半筋5A：不包含 5,8，包含 2
    {"half_suji_4a",  {3, 6},    {0},    3},   // 半筋4A：不包含 4,7，包含 1
    {"half_suji_4b",  {0, 3},    {6},    3},   // 半筋4B：不包含 1,4，包含 7
    {"suji_3",        {2},       {5},    2},   // 筋3：不包含 3，包含 6
    {"suji_2",        {1},       {4},    1},   // 筋2：不包含 2，包含 5
    {"suji_1",        {0},       {3},    0},   // 筋1：不包含 1，包含 4
    {"double_suji_5", {4},       {1, 7}, 4},   // 两筋5：不包含 5，包含 2,8
    {"double_suji_4", {3},       {0, 6}, 3},   // 两筋4：不包含 4，包含 1,7
};
constexpr size_t TARGET_GROUP_COUNT = sizeof(g_target_groups) / sizeof(g_target_groups[0]);

// 37 索引转 34 索引（即忽略赤5）
uint8_t hai37_to_hai34(uint8_t hai37)
{
    return hai37 >= AKA_OFFSET ? static_cast<uint8_t>((hai37 - AKA_OFFSET) * 9 + 4) : hai37;
}

// 原始牌转 37 索引
uint8_t raw_to_hai37(uint8_t hai136)
{
    return is_aka_dora(hai136) ? static_cast<uint8_t>(AKA_OFFSET + (hai136 / 4) / 9)
                               : static_cast<uint8_t>(hai136 / 4);
}


// 对称扩展前的查询
struct RichiTargetQuery {
    vector<uint8_t> must_not_have;          // 禁牌：构建时花色内 0-8，展开后为 34 索引
    vector<uint8_t> must_have;              // 必牌：构建时花色内 0-8，展开后为 34 索引（含宣言牌）
    uint8_t target = 0;                     // 目标牌，34 索引
    int8_t first = -1;                      // 顺序第一张，37 索引，-1 表示不作要求
    int8_t second = -1;                     // 顺序第二张，37 索引，-1 表示无顺序要求
    int8_t declaration = -1;                // 断言立直宣言牌，37 索引，-1 表示不作要求
    int8_t exact_first_turn = -1;           // first 的切出巡目，-1 表示不作要求
    int8_t not_cut = -1;                    // 断言该牌从未被切出（37 索引），-1 表示不作要求
    int8_t must_cut = -1;                   // 断言该牌至少切出过一次（37 索引，含宣言牌），-1 表示不作要求
    bool dora_must_differ_from_suit = true; // 所有入口：首张表宝牌指示牌须与目标牌花色不同
    uint8_t order_suit = 0;                 // 目标牌花色（历史命名），由对称扩展按场景设置
    uint8_t exact_richi_turn = 9;           // 立直巡目（精确匹配）
};


// 一次观测：一局里一个玩家的一次立直
struct RichiTargetSample {
    uint16_t query_idx;                     // 命中的查询下标
    uint8_t turn_first;                     // first 的最早切出巡目（不作要求时为 0）
    uint8_t turn_second;                    // second 的最早切出巡目（无 second 时为 0）
    bool wait_target;                       // 立直时待牌是否包含 target
    uint8_t wait_type;                      // 听牌类型，未听 target 时为 255
};


// 累加器：边遍历边求和，最后一次性算出比率与平均巡目
struct RichiTargetAcc {
    int32_t denominator = 0;
    int32_t numerator = 0;
    int64_t sum_turn_first = 0;
    int64_t sum_turn_second = 0;
    int32_t cnt_turn_first = 0;
    int32_t cnt_turn_second = 0;

    void add(const RichiTargetSample &sample)
    {
        ++ denominator;
        if (sample.wait_target) {
            ++ numerator;
        }
        if (sample.turn_first != 0) {
            sum_turn_first += sample.turn_first;
            ++ cnt_turn_first;
        }
        if (sample.turn_second != 0) {
            sum_turn_second += sample.turn_second;
            ++ cnt_turn_second;
        }
    }

    RichiTargetStat finalize() const
    {
        RichiTargetStat stat{};
        stat.denominator = denominator;
        stat.numerator = numerator;
        stat.rate = denominator > 0 ? static_cast<double>(numerator) / denominator : 0.0;
        stat.has_param1 = cnt_turn_first > 0;
        stat.param1 = cnt_turn_first > 0 ? static_cast<double>(sum_turn_first) / cnt_turn_first : 0.0;
        stat.has_param2 = cnt_turn_second > 0;
        stat.param2 = cnt_turn_second > 0 ? static_cast<double>(sum_turn_second) / cnt_turn_second : 0.0;
        return stat;
    }
};


// 听牌类型累加器：总样本 + 七类命中样本数
struct RichiTargetWaitTypeAcc {
    int32_t denominator = 0;
    int32_t two_sided = 0;
    int32_t three_sided = 0;
    int32_t shanpon = 0;
    int32_t tanki_a = 0;
    int32_t tanki_b = 0;
    int32_t bad = 0;
    int32_t composite = 0;

    void add(const RichiTargetSample &sample)
    {
        ++ denominator;
        switch (sample.wait_type) {
            case static_cast<uint8_t>(TenPaiWaitType::TWO_SIDED):   ++ two_sided; break;
            case static_cast<uint8_t>(TenPaiWaitType::THREE_SIDED): ++ three_sided; break;
            case static_cast<uint8_t>(TenPaiWaitType::SHANPON):     ++ shanpon; break;
            case static_cast<uint8_t>(TenPaiWaitType::TANKI_A):     ++ tanki_a; break;
            case static_cast<uint8_t>(TenPaiWaitType::TANKI_B):     ++ tanki_b; break;
            case static_cast<uint8_t>(TenPaiWaitType::BAD):         ++ bad; break;
            case static_cast<uint8_t>(TenPaiWaitType::COMPOSITE):   ++ composite; break;
            default: break;                                         // 未听 target
        }
    }

    RichiTargetWaitTypeStat finalize() const
    {
        RichiTargetWaitTypeStat stat{};
        stat.denominator = denominator;
        stat.two_sided = two_sided;
        stat.three_sided = three_sided;
        stat.shanpon = shanpon;
        stat.tanki_a = tanki_a;
        stat.tanki_b = tanki_b;
        stat.bad = bad;
        stat.composite = composite;
        return stat;
    }
};


// 只做切牌层面的判定：宝牌花色、宣言牌断言、禁牌/必牌、顺序、first 的巡目
bool match_target_prefix(const RoundTracer &tracer, const RichiTargetQuery &query,
                         const array<uint8_t, 34> &cuts34, const array<uint8_t, 37> &cuts37,
                         uint8_t declaration37, int32_t &turn_first, int32_t &turn_second)
{
    if (query.dora_must_differ_from_suit) {       // 如果要求首张表宝牌指示牌与手顺不同色
        uint8_t dora = tracer.m_dora[0];
        if (dora == HaiType::NO_HAI) {
            return false;
        }
        if ((dora / 4) / 9 == query.order_suit) { // m_dora 存的是136张牌ID，先转34索引再取花色
            return false;
        }
    }
    uint8_t declaration34 = hai37_to_hai34(declaration37);
    if (query.declaration >= 0 && declaration37 != static_cast<uint8_t>(query.declaration)) {
        return false;                             // 断言立直宣言牌
    }
    for (auto forbidden: query.must_not_have) {   // 禁牌，宣言牌本身也算
        if (forbidden == declaration34 || cuts34[forbidden] != HaiType::NO_HAI) {
            return false;
        }
    }
    for (auto required: query.must_have) {        // 必牌，宣言牌本身也算
        if (required != declaration34 && cuts34[required] == HaiType::NO_HAI) {
            return false;
        }
    }
    turn_first = -1;
    turn_second = -1;
    if (query.first >= 0) {                       // 顺序第一张：必须切过
        turn_first = cuts37[query.first];
        if (turn_first == HaiType::NO_HAI) {
            return false;
        }
    }
    if (query.second >= 0) {                      // 顺序第二张：必须切过且晚于第一张
        turn_second = cuts37[query.second];
        if (turn_second == HaiType::NO_HAI || turn_first >= turn_second) {
            return false;                         // 如 "131" 不算先3后1
        }
    }
    if (query.not_cut >= 0 &&
        (cuts37[query.not_cut] != HaiType::NO_HAI ||
         declaration37 == static_cast<uint8_t>(query.not_cut))) {
        return false;                             // 断言该牌从未切出（含宣言牌）
    }
    if (query.must_cut >= 0 &&
        (cuts37[query.must_cut] == HaiType::NO_HAI &&
         declaration37 != static_cast<uint8_t>(query.must_cut))) {
        return false;                             // 断言该牌至少切出过一次（含宣言牌）
    }
    if (query.exact_first_turn >= 0 && turn_first != query.exact_first_turn) {
        return false;                             // first 的切出巡目必须匹配
    }
    return true;
}


bool has_ten_pai(const AllTenHai &ten_pai, uint8_t target)
{
    for (uint8_t i = 0; i < 16 && ten_pai[i] != HaiType::NO_HAI; ++ i) {
        if (ten_pai[i] == target) {
            return true;
        }
    }
    return false;
}


// 对称扩展：把"花色内坐标(0-8)"的查询展开成 3 花色 x 2 镜像 = 6 个查询
// 例：first=0(1), second=2(3), target=1(2) 会展开出 1-3↔2、9-7↔8 在 万/饼/索 三色上的 6 组
vector<RichiTargetQuery> expand_target_query(const RichiTargetQuery &base)
{
    vector<RichiTargetQuery> ans;
    for (uint8_t suit = 0; suit < 3; ++ suit) {
        for (uint8_t mirror = 0; mirror < 2; ++ mirror) {
            auto map_hai = [suit, mirror](int8_t hai) -> int8_t {
                if (hai < 0) {
                    return -1;
                }
                if (hai == AKA_HAI) {                // 赤5：5 是中点，镜像不变
                    return static_cast<int8_t>(AKA_OFFSET + suit);
                }
                uint8_t local = static_cast<uint8_t>(hai);
                if (mirror) {
                    local = 8 - local;            // 花色内镜像：1↔9, 2↔8, ...
                }
                return static_cast<int8_t>(9 * suit + local);
            };
            auto map_hai_vec = [&map_hai](const vector<uint8_t> &src) {
                vector<uint8_t> dst;
                dst.reserve(src.size());
                for (auto hai: src) {
                    dst.push_back(static_cast<uint8_t>(map_hai(static_cast<int8_t>(hai))));
                }
                return dst;
            };
            RichiTargetQuery query = base;
            query.first = map_hai(base.first);
            query.second = map_hai(base.second);
            query.declaration = map_hai(base.declaration);
            query.not_cut = map_hai(base.not_cut);
            query.must_cut = map_hai(base.must_cut);
            query.target = static_cast<uint8_t>(map_hai(base.target));
            query.order_suit = suit;
            query.must_not_have = map_hai_vec(base.must_not_have);
            query.must_have = map_hai_vec(base.must_have);
            ans.emplace_back(std::move(query));
        }
    }
    return ans;
}


// 预过滤：只有目标巡目立直的玩家才值得追踪（未立直玩家的 richi_num 为 UINT8_MAX）
bool mark_watched_players(const RoundData &round_, uint8_t richi_turn, array<bool, 4> &watch)
{
    for (uint8_t who = 0; who < 4; ++ who) {
        watch[who] = (round_.m_players[who].richi_num == richi_turn);
    }
    return watch[0] || watch[1] || watch[2] || watch[3];
}


vector<RichiTargetSample> collect_target_samples(const MjlogGameContainer &container,
                                                const vector<RichiTargetQuery> &queries)
{
    TenPaiCheck::preprocess();

    vector<RichiTargetSample> ans;
    array<bool, 4> watch{};
    vector<int32_t> turn_first(queries.size());
    vector<int32_t> turn_second(queries.size());
    vector<uint16_t> hits;
    const uint8_t richi_turn = queries[0].exact_richi_turn;           // 对称扩展出的查询巡目相同

    for (const auto &game: container.m_games) {
        for (const auto &round_: game.m_rounds) {
            if (!mark_watched_players(round_, richi_turn, watch)) {   // 绝大多数小局在这里就被跳过
                continue;
            }
            RoundTracer tracer(round_);
            array<array<uint8_t, 37>, 4> cuts37;                      // 严格：赤5 与 5 分开
            array<array<uint8_t, 34>, 4> cuts34;                      // 合并：赤5 并入 5
            for (auto &cut: cuts37) {
                cut.fill(HaiType::NO_HAI);
            }
            for (auto &cut: cuts34) {
                cut.fill(HaiType::NO_HAI);
            }
            array<bool, 4> pending{};                                 // 见过 RICHI1 但尚未见到其宣言牌
            while (tracer.m_it != round_.m_actions.end()) {
                // 先取出待执行的动作再推进：既要拿到"刚打出的那张牌"，也要覆盖最后一个动作
                const Action action = *tracer.m_it;
                tracer.do_action();
                const uint8_t who = action.get_who();
                if (!watch[who]) {
                    continue;
                }
                if (action.is_richi1()) {
                    pending[who] = true;
                } else if (action.is_defg()) {
                    const uint8_t hai = raw_to_hai37(action.put.m_value);
                    if (!pending[who]) {                              // 普通切牌，记首次切出巡目
                        const uint8_t now = tracer.m_sub_round[who];
                        uint8_t &strict_turn = cuts37[who][hai];
                        if (strict_turn == HaiType::NO_HAI) {
                            strict_turn = now;
                        }
                        uint8_t &merged_turn = cuts34[who][hai37_to_hai34(hai)];
                        if (merged_turn == HaiType::NO_HAI) {
                            merged_turn = now;
                        }
                        continue;
                    }
                    pending[who] = false;                             // 这张是立直宣言牌，此时手牌恰为13张
                    hits.clear();
                    for (size_t i = 0; i < queries.size(); ++ i) {
                        if (match_target_prefix(tracer, queries[i], cuts34[who], cuts37[who], hai,
                                                     turn_first[i], turn_second[i])) {
                            hits.push_back(static_cast<uint16_t>(i));
                        }
                    }
                    const HaiMsg &hand = tracer.m_hai_private[who];
                    uint32_t hai_cnt = hand.all_cnt[0] + hand.all_cnt[1] + hand.all_cnt[2] + hand.all_cnt[3];
                    // 立直时必为13张；命中的查询共享同一次听牌计算
                    if (!hits.empty() && hai_cnt + 3 * hand.meld_cnt == 13) {
                        AllTenHai ten_pai = TenPaiCheck::get_all_ten_pai(hand);
                        const uint8_t hand_wait_type =
                            static_cast<uint8_t>(TenPaiCheck::get_wait_type(ten_pai, hand));
                        for (auto idx: hits) {
                            RichiTargetSample sample{};
                            sample.query_idx = idx;
                            sample.turn_first = turn_first[idx] < 0 ? 0 : static_cast<uint8_t>(turn_first[idx]);
                            sample.turn_second = turn_second[idx] < 0 ? 0 : static_cast<uint8_t>(turn_second[idx]);
                            sample.wait_target = has_ten_pai(ten_pai, queries[idx].target);
                            sample.wait_type = sample.wait_target ? hand_wait_type : 255;
                            ans.emplace_back(sample);
                        }
                    }
                }
            }
        }
    }
    return ans;
}


bool contains_hai(const vector<uint8_t> &vec, uint8_t value)
{
    for (auto v: vec) {
        if (v == value) {
            return true;
        }
    }
    return false;
}


// 目标牌断言视角：赤5 等同于 5
uint8_t aka_as_five(uint8_t hai)
{
    return hai == AKA_HAI ? 4 : hai;
}


// 牌面名：0-8 -> "1".."9"，9 -> "0"（赤5）
string hai_name(int8_t hai)
{
    return hai == AKA_HAI ? string("0") : to_string(static_cast<int32_t>(hai) + 1);
}


// 按目标牌断言追加一条查询
void add_query(vector<RichiTargetQuery> &queries, vector<string> &keys, size_t group,
               int8_t first, int8_t second, int8_t declaration, int8_t first_turn, const string &key)
{
    RichiTargetQuery query;
    query.must_not_have = g_target_groups[group].forbid;
    query.must_have = g_target_groups[group].must;
    query.target = g_target_groups[group].target;
    query.first = first;
    query.second = second;
    query.declaration = declaration;
    query.exact_first_turn = first_turn;
    queries.emplace_back(std::move(query));
    keys.push_back(key);
}


// 原始：只按目标牌断言筛选
void build_raw_queries(vector<RichiTargetQuery> &queries, vector<string> &keys)
{
    for (size_t g = 0; g < TARGET_GROUP_COUNT; ++ g) {
        add_query(queries, keys, g, -1, -1, -1, -1, g_target_groups[g].name);
    }
}


// 手顺：先切 X 再切 Y（都是立直前切牌，X 首次打出早于 Y）
void build_order_queries(vector<RichiTargetQuery> &queries, vector<string> &keys)
{
    static const uint8_t pairs[][2] = {
        // 后切 1：先切 3/4/5/赤5
        {2, 0}, {3, 0}, {4, 0}, {9, 0},
        // 后切 2：先切 4/5/赤5/6
        {3, 1}, {4, 1}, {9, 1}, {5, 1},
        // 后切 3：先切 4/5/赤5/6/7
        {3, 2}, {4, 2}, {9, 2}, {5, 2}, {6, 2},
        // 先切 1：后切 3/4/5/赤5
        {0, 2}, {0, 3}, {0, 4}, {0, 9},
        // 先切 2：后切 4/5/赤5/6
        {1, 3}, {1, 4}, {1, 9}, {1, 5},
        // 先切 3：后切 4/5/赤5/6/7
        {2, 3}, {2, 4}, {2, 9}, {2, 5}, {2, 6},
    };
    for (const auto &pair: pairs) {
        const uint8_t first = pair[0];
        const uint8_t second = pair[1];
        for (size_t g = 0; g < TARGET_GROUP_COUNT; ++ g) {
            if (contains_hai(g_target_groups[g].forbid, aka_as_five(first)) ||
                contains_hai(g_target_groups[g].forbid, aka_as_five(second))) {
                continue;                               // 与目标牌断言矛盾
            }
            add_query(queries, keys, g, static_cast<int8_t>(first), static_cast<int8_t>(second), -1, -1,
                      hai_name(static_cast<int8_t>(first)) + ">" + hai_name(static_cast<int8_t>(second)) +
                      "|" + g_target_groups[g].name);
        }
    }
}


// 外侧：早巡打过单张 X，按 X 的切出巡目 1-8 分组，另加"X 从未被打出"的对照
void build_outer_queries(vector<RichiTargetQuery> &queries, vector<string> &keys)
{
    static const uint8_t singles[][2] = {
        {1, 4}, {1, 10},                    // 打过2，目标1：无筋1 / 筋1
        {2, 4}, {2, 10},                    // 打过3，目标1
        {2, 3}, {2, 9},                     // 打过3，目标2：无筋2 / 筋2
        {3, 3}, {3, 9},                     // 打过4，目标2
        {3, 2}, {3, 8},                     // 打过4，目标3：无筋3 / 筋3
        {4, 4}, {4, 10},                    // 打过5，目标1
        {9, 4}, {9, 10},                    // 打过0，目标1
        {4, 2}, {4, 8},                     // 打过5，目标3：无筋3 / 筋3
        {9, 2}, {9, 8},                     // 打过0，目标3
        {4, 1}, {4, 6}, {4, 7}, {4, 12},    // 打过5，目标4：无筋4 / 半筋4A / 半筋4B / 两筋4
        {9, 1}, {9, 6}, {9, 7}, {9, 12},    // 打过0，目标4
    };
    for (const auto &single: singles) {
        const auto hai = static_cast<int8_t>(single[0]);
        const size_t group = single[1];
        const string prefix = hai_name(hai) + ">" +
                              to_string(static_cast<int32_t>(g_target_groups[group].target) + 1) + "|" +
                              g_target_groups[group].name;
        for (int turn = 1; turn <= 8; ++ turn) {
            add_query(queries, keys, group, hai, -1, -1, static_cast<int8_t>(turn),
                      prefix + "|t" + to_string(turn));
        }
        RichiTargetQuery query;                         // 对照组：X 从未被打出
        query.must_not_have = g_target_groups[group].forbid;
        query.must_have = g_target_groups[group].must;
        query.target = g_target_groups[group].target;
        query.not_cut = hai;
        queries.emplace_back(std::move(query));
        keys.push_back(prefix + "|none");
    }
}


// 宣言牌：按立直宣言牌分组（1-9 + 赤5）
void build_declare_queries(vector<RichiTargetQuery> &queries, vector<string> &keys)
{
    static const uint8_t declarations[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (auto decl: declarations) {
        for (size_t g = 0; g < TARGET_GROUP_COUNT; ++ g) {
            if (contains_hai(g_target_groups[g].forbid, aka_as_five(decl))) {
                continue;                               // 与目标牌断言矛盾
            }
            add_query(queries, keys, g, -1, -1, static_cast<int8_t>(decl), -1,
                      "decl" + hai_name(static_cast<int8_t>(decl)) + "|" + g_target_groups[g].name);
        }
    }
}


// 里筋：宣言牌 X 与目标牌 T 的关系（X = T + 4；T=1 时 X=5/0）
//   gap4 = 间4里筋：宣言 X + 无筋T（不额外限制相邻牌）
//   noAB = 宣言 X + 无筋T + 早巡未打 A/B（A=T+1, B=T+2）
//   cutA = 宣言 X + 无筋T + 早巡打过 A
//   cutB = 宣言 X + 无筋T + 早巡打过 B
//   all  = 全体无筋T（不限宣言牌）
void build_ura_queries(vector<RichiTargetQuery> &queries, vector<string> &keys, uint8_t richi_turn = 9)
{
    struct UraPair {
        uint8_t decl;                       // 37 索引（9 = 赤5）
        size_t group;                       // non_suji_T
        uint8_t a;                          // 34 索引
        uint8_t b;                          // 34 索引
    };
    static const UraPair pairs[] = {
        {4, 4, 1, 2},                       // 5>1：non_suji_1，相邻 2/3
        {9, 4, 1, 2},                       // 0>1：赤5>1
        {5, 3, 2, 3},                       // 6>2：non_suji_2，相邻 3/4
        {6, 2, 3, 4},                       // 7>3：non_suji_3，相邻 4/5
        {7, 1, 4, 5},                       // 8>4：non_suji_4，相邻 5/6
    };
    static const char *cats[] = {"gap4", "noAB", "cutA", "cutB", "all"};
    for (const auto &p: pairs) {
        const auto &g = g_target_groups[p.group];
        const string prefix = "ura_" + hai_name(static_cast<int8_t>(p.decl)) + ">" +
                              to_string(static_cast<int32_t>(g.target) + 1) + "|";
        for (size_t c = 0; c < 5; ++ c) {
            RichiTargetQuery query;
            query.must_not_have = g.forbid;
            query.must_have = g.must;
            query.target = g.target;
            query.exact_richi_turn = richi_turn;
            if (c == 0) {                   // gap4
                query.declaration = static_cast<int8_t>(p.decl);
            } else if (c == 1) {            // noAB
                query.declaration = static_cast<int8_t>(p.decl);
                query.must_not_have.push_back(p.a);
                query.must_not_have.push_back(p.b);
            } else if (c == 2) {            // cutA
                query.declaration = static_cast<int8_t>(p.decl);
                query.must_have.push_back(p.a);
            } else if (c == 3) {            // cutB
                query.declaration = static_cast<int8_t>(p.decl);
                query.must_have.push_back(p.b);
            }                               // c == 4: all
            queries.emplace_back(std::move(query));
            keys.push_back(prefix + cats[c]);
        }
    }
}


// 条件：打过 X 前提下的 raw 13 组听率（X=1..5,0,6..9；另加全体=raw）
// 与目标牌断言矛盾的格子不生成（例如无筋5 与 打过5）
void build_condition_queries(vector<RichiTargetQuery> &queries, vector<string> &keys)
{
    static const int8_t conds[] = {0, 1, 2, 3, 4, 9, 5, 6, 7, 8};  // 1,2,3,4,5,0,6,7,8,9
    for (auto cut: conds) {
        for (size_t g = 0; g < TARGET_GROUP_COUNT; ++ g) {
            if (contains_hai(g_target_groups[g].forbid,
                             aka_as_five(static_cast<uint8_t>(cut)))) {
                continue;                       // 与目标牌断言矛盾
            }
            RichiTargetQuery query;
            query.must_not_have = g_target_groups[g].forbid;
            query.must_have = g_target_groups[g].must;
            query.target = g_target_groups[g].target;
            query.must_cut = cut;
            queries.emplace_back(std::move(query));
            keys.push_back("cond_" + hai_name(cut) + "|" + g_target_groups[g].name);
        }
    }
    for (size_t g = 0; g < TARGET_GROUP_COUNT; ++ g) {          // 全体 = raw
        RichiTargetQuery query;
        query.must_not_have = g_target_groups[g].forbid;
        query.must_have = g_target_groups[g].must;
        query.target = g_target_groups[g].target;
        queries.emplace_back(std::move(query));
        keys.push_back("cond_all|" + string(g_target_groups[g].name));
    }
}


// 执行：对称扩展 -> 采样 -> 聚合
RichiTargetStatMap run_target_queries(const MjlogGameContainer &container,
                                      const vector<RichiTargetQuery> &queries,
                                      const vector<string> &keys)
{
    vector<RichiTargetQuery> expanded;              // 每条查询展开成 6 个场景
    expanded.reserve(queries.size() * SCENARIO_COUNT);
    for (const auto &query: queries) {
        auto one = expand_target_query(query);
        expanded.insert(expanded.end(), one.begin(), one.end());
    }
    vector<RichiTargetAcc> accs(queries.size());
    for (const auto &sample: collect_target_samples(container, expanded)) {
        accs[sample.query_idx / SCENARIO_COUNT].add(sample);
    }
    RichiTargetStatMap ans;
    for (size_t i = 0; i < keys.size(); ++ i) {
        ans[keys[i]] = accs[i].finalize();
    }
    return ans;
}


RichiTargetWaitTypeStatMap run_target_wait_type_queries(const MjlogGameContainer &container,
                                                        const vector<RichiTargetQuery> &queries,
                                                        const vector<string> &keys)
{
    vector<RichiTargetQuery> expanded;
    expanded.reserve(queries.size() * SCENARIO_COUNT);
    for (const auto &query: queries) {
        auto one = expand_target_query(query);
        expanded.insert(expanded.end(), one.begin(), one.end());
    }
    vector<RichiTargetWaitTypeAcc> accs(queries.size());
    for (const auto &sample: collect_target_samples(container, expanded)) {
        accs[sample.query_idx / SCENARIO_COUNT].add(sample);
    }
    RichiTargetWaitTypeStatMap ans;
    for (size_t i = 0; i < keys.size(); ++ i) {
        ans[keys[i]] = accs[i].finalize();
    }
    return ans;
}

}   // namespace


RichiTargetStatMap stats_richi_target_raw(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_raw_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_order(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_order_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_outer(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_outer_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_round_declare(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_declare_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_ura(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_ura_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_ura_turn(const MjlogGameContainer &container, uint8_t richi_turn)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_ura_queries(queries, keys, richi_turn);
    return run_target_queries(container, queries, keys);
}


RichiTargetWaitTypeStatMap stats_richi_target_ura_wait_type_turn(
        const MjlogGameContainer &container, uint8_t richi_turn)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_ura_queries(queries, keys, richi_turn);
    return run_target_wait_type_queries(container, queries, keys);
}


RichiTargetStatMap stats_richi_target_condition(const MjlogGameContainer &container)
{
    vector<RichiTargetQuery> queries;
    vector<string> keys;
    build_condition_queries(queries, keys);
    return run_target_queries(container, queries, keys);
}


#define DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(func_name, builder)  \
RichiTargetWaitTypeStatMap func_name(const MjlogGameContainer &container)  \
{  \
    vector<RichiTargetQuery> queries;  \
    vector<string> keys;  \
    builder(queries, keys);  \
    return run_target_wait_type_queries(container, queries, keys);  \
}

DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_raw_wait_type, build_raw_queries)
DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_order_wait_type, build_order_queries)
DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_outer_wait_type, build_outer_queries)
DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_round_declare_wait_type, build_declare_queries)
DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_ura_wait_type, build_ura_queries)
DEFINE_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_condition_wait_type, build_condition_queries)


}   // namespace Hasaki
