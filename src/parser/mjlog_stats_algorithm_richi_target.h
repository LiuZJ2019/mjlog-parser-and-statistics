/**
 * @file        mjlog_stats_algorithm_richi_target.h
 * @brief       立直目标牌（待牌）统计
 * @copyright   Copyright (c) 2026, Hasaki. All rights reserved.
 * @license     MIT License (see LICENSE file for details)
 * @author      间宫羽咲sama (Hasaki)
 * @date        2026-12-04
 * @version     1.0.0
 * @details     原始/手顺/外侧/宣言牌四个入口，立直巡目固定第 9 巡
 */
#ifndef HASAKI_MJLOG_PARSER_PARSER_MJLOG_STATS_ALGORITHM_RICHI_TARGET_H_
#define HASAKI_MJLOG_PARSER_PARSER_MJLOG_STATS_ALGORITHM_RICHI_TARGET_H_

#include "parser/mjlog_container.h"
#include "util/json_util.h"


namespace Hasaki {

// 立直目标牌（待牌）统计：假设与宝牌不同花色，按 3花色 × 2镜像 展开后聚合
#define DECLARE_FUNC_RICHI_TARGET_STAT(func_name)  \
RichiTargetStatMap func_name(const MjlogGameContainer &container);

DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_raw)                          // 原始听率
DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_order)                        // 带手顺（先X后Y）
DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_outer)                        // 外侧（早巡打过X）
DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_round_declare)                // 宣言牌
DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_ura)                          // 里筋
DECLARE_FUNC_RICHI_TARGET_STAT(stats_richi_target_condition)                    // 打过X条件下的raw

#define DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(func_name)  \
RichiTargetWaitTypeStatMap func_name(const MjlogGameContainer &container);

DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_raw_wait_type)
DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_order_wait_type)
DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_outer_wait_type)
DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_round_declare_wait_type)
DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_ura_wait_type)
DECLARE_FUNC_RICHI_TARGET_WAIT_TYPE_STAT(stats_richi_target_condition_wait_type)

// 指定立直巡目的里筋（常规入口固定第 9 巡，这里用于 6 巡等对照表）
RichiTargetStatMap stats_richi_target_ura_turn(const MjlogGameContainer &container, uint8_t richi_turn);
RichiTargetWaitTypeStatMap stats_richi_target_ura_wait_type_turn(
        const MjlogGameContainer &container, uint8_t richi_turn);

}   // namespace Hasaki

#endif //HASAKI_MJLOG_PARSER_PARSER_MJLOG_STATS_ALGORITHM_RICHI_TARGET_H_
