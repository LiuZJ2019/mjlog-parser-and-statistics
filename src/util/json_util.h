/**
 * @file        json_util.h
 * @brief       将输出转换为json格式，用于外部程序分析
 * @copyright   Copyright (c) 2026, Hasaki. All rights reserved.
 * @license     MIT License (see LICENSE file for details)
 * @author      间宫羽咲sama (Hasaki)
 * @date        2026-05-05
 * @version     1.0.0
 * @details     将输出转换为json格式，用于外部程序分析，仅main.cpp使用
 */
#ifndef HASAKI_MJLOG_PARSER_UTIL_JSON_UTIL_H_
#define HASAKI_MJLOG_PARSER_UTIL_JSON_UTIL_H_


#include <map>
#include <tuple>
#include <vector>
#include <string>
#include <cstdint>
#include <variant>

namespace Hasaki {

using std::map;
using std::pair;
using std::tuple;
using std::vector;
using std::string;
using std::variant;

#define JSON_TYPE_LIST          \
    X(NUM_OCCUR_TIME)           \
    X(NUM_TO_MEAN_STD_SAMPLE)   \
    X(BIT_SET_TO_OCCUR_TIME)    \
    X(RICHI_TARGET_STAT)

enum class JsonOutputDataType {
#define X(name) name,
    JSON_TYPE_LIST
#undef X
};

// 立直目标牌（待牌）统计结果，一条记录对应一个分组
struct RichiTargetStat {
    int32_t denominator;    // 分母：满足筛选条件的样本数
    int32_t numerator;      // 分子：其中立直时待牌包含目标牌的样本数
    double rate;            // numerator / denominator
    double param1;          // 顺序第一张（无顺序要求时为唯一一张）的平均切出巡目
    double param2;          // 顺序第二张的平均切出巡目（无顺序要求时无效）
    bool has_param1;        // param1 是否有效
    bool has_param2;        // param2 是否有效
};

using RichiTargetStatMap = map<string, RichiTargetStat>;

using JsonOutputData = variant<
    map<int32_t, int32_t>,
    map<int32_t, map<int32_t, int32_t> >,
    map<int32_t, map<uint64_t, int32_t> >,
    RichiTargetStatMap
>;

struct JsonContainer {
    vector<tuple<string, JsonOutputDataType, JsonOutputData> > all_data;

    JsonContainer()=default;

    void add_data(const string &name, JsonOutputDataType type, JsonOutputData data);
    string to_json_string() const;

    template<JsonOutputDataType T>
    string to_json_string(const JsonOutputData &data) const;
};

}   // namespace Hasaki

#endif //HASAKI_MJLOG_PARSER_UTIL_JSON_UTIL_H_
