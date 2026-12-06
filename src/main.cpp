#include <iostream>
#include <chrono>
#include <fstream>
#include <filesystem>   // 新增：用于路径校验与拼接
#include <cstdint>
#include <vector>
#include "parser/mjlog_tenpai.h"
#include "parser/mjlog_stats_algorithm.h"
#include "parser/mjlog_stats_algorithm_richi_target.h"
#include "util/json_util.h"

using namespace std;
using namespace chrono;
using namespace Hasaki;
namespace fs = std::filesystem;  // 别名，方便使用


MjlogGameContainer load_main_data(const vector<string> &paths, const string &suffix)
{
    auto load_start = steady_clock::now();

    auto container = MjlogGameContainer();
    for (const auto &path: paths) {
        auto name2path = Hasaki::getAllPath(path, suffix);
        for (auto &[filename, full_path]: name2path) {
            deque<uint8_t> q_ = Hasaki::load_hskmjlog(full_path);
            container.read_bytes(q_);
        }
    }

    cout << "Data loaded success. Games: " << container.m_games.size() << endl;
    auto load_end = steady_clock::now();
    auto load_us = duration_cast<microseconds>(load_end - load_start).count();
    cout << "Data load time: " << (load_us / 1'000'000.0) << "s" << endl;
    return container;
}


bool write_json_file(const JsonContainer &jsonContainer, const string &path)
{
    ofstream ofs(path);
    if (!ofs.is_open()) {
        cerr << "Error: cannot open output json: " << path << endl;
        return false;
    }
    ofs << jsonContainer.to_json_string() << endl;
    return true;
}


bool convert_xml_to_hskmjlog(const string &input_dir, const string &output_dir, bool is_check)
{
    auto convert_start = steady_clock::now();

    size_t game_cnt = 0;
    auto subdir_vec = Hasaki::get_subdirectories(input_dir);
    for (const auto &[subdir_path, dir_name]: subdir_vec) {
        auto name2path = Hasaki::getAllPath(subdir_path, ".xml");
        Hasaki::MjlogGameContainer container;
        for (auto &[filename, full_path]: name2path) {
            auto u8str = Hasaki::readAsUtf8String(full_path);
            container.read_one_xml(u8str);
        }
        // 这个if是用来测试输出的.hskmjlog和内存里的内容是否一致的（也可以用test_bytes_output，这个是测试bytes输入输出的一致性）
        // 这个test很费性能，debug用就行，如果需要性能，这段代码可以删去
        if (is_check) {
            if (!container.test_bytes_output() || !container.test_xml_output()) {
                cout << "error!" << endl;
                return false;
            }
        }
        Buffer q;
        container.write_bytes(q);
        Hasaki::save_hskmjlog(fs::path(output_dir) / (dir_name + ".hskmjlog"), q);
        game_cnt += container.m_games.size();
    }

    cout << "convert_xml_to_hskmjlog success. Game: " << game_cnt << endl;
    auto convert_end = steady_clock::now();
    auto convert_us = duration_cast<microseconds>(convert_end - convert_start).count();
    cout << "convert_xml_to_hskmjlog time: " << (convert_us / 1'000'000.0) << "s" << endl;

    return true;
}


#define EXECUTE_STATS(method, data_type)                                        \
{                                                                               \
    auto temp_data = method(container);                                         \
    jsonContainer.add_data(#method, JsonOutputDataType::data_type, temp_data);  \
}

void ten_pai_check_preprocess()
{
    auto stats_start = steady_clock::now();

    TenPaiCheck::preprocess();

    auto stats_end = steady_clock::now();
    auto stats_us = duration_cast<microseconds>(stats_end - stats_start).count();
    cout << "ten_pai_check_preprocess success." << endl;
    cout << "ten_pai_check_preprocess time: " << (stats_us / 1'000'000.0) << "s" << endl;
}

void do_stats_algorithm(const MjlogGameContainer &container, const string &path)
{
    auto stats_start = steady_clock::now();
    JsonContainer jsonContainer;

    EXECUTE_STATS(stats_richi_player_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_game_round, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_round_continue_oya, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_round_end_type, NUM_OCCUR_TIME)

    EXECUTE_STATS(stats_agari_richi_ok_dora_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_agari_first_richi_ok_dora_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_agari_chasing_richi_ok_dora_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_agari_be_chased_richi_ok_dora_num, NUM_OCCUR_TIME)

    EXECUTE_STATS(stats_richi_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_richi_ok_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_first_richi_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_first_richi_ok_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_chasing_richi_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_chasing_richi_ok_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_be_chased_richi_num, NUM_OCCUR_TIME)
    EXECUTE_STATS(stats_be_chased_richi_ok_num, NUM_OCCUR_TIME)

    EXECUTE_STATS(stats_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_oya_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_not_oya_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_oya_richi_n_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_oya_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_not_oya_richi_n_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_not_oya_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_first_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_first_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_first_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_chasing_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_chasing_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_chasing_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_be_chased_richi_n_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_be_ron_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_be_tsumo_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_draw_gain, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_ryuukyoku_gain, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_be_chased_richi_n_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_be_ron_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_be_tsumo_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_draw_rate, NUM_TO_MEAN_STD_SAMPLE)
    EXECUTE_STATS(stats_be_chased_richi_n_ryuukyoku_rate, NUM_TO_MEAN_STD_SAMPLE)

    EXECUTE_STATS(stats_richi_tenpai_content, BIT_SET_TO_OCCUR_TIME)

    EXECUTE_STATS(stats_richi_target_raw, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_order, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_outer, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_round_declare, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_ura, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_condition, RICHI_TARGET_STAT)
    EXECUTE_STATS(stats_richi_target_raw_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)
    EXECUTE_STATS(stats_richi_target_order_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)
    EXECUTE_STATS(stats_richi_target_outer_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)
    EXECUTE_STATS(stats_richi_target_round_declare_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)
    EXECUTE_STATS(stats_richi_target_ura_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)
    EXECUTE_STATS(stats_richi_target_condition_wait_type, RICHI_TARGET_WAIT_TYPE_STAT)

    auto stats_end = steady_clock::now();
    auto stats_us = duration_cast<microseconds>(stats_end - stats_start).count();
    cout << "do_stats_algorithm success. Algorithm: " << jsonContainer.all_data.size() << endl;
    cout << "do_stats_algorithm time: " << (stats_us / 1'000'000.0) << "s" << endl;

    write_json_file(jsonContainer, path);
}


int main(int argc, char* argv[])
{
    // ---------- 命令行参数解析 ----------
    if (argc < 2) {
        cerr << "Usage:\n"
             << "  " << argv[0] << " preprocess <input_dir> <output_dir> [check=true|false]\n"
             << "  " << argv[0] << " stats <input_dir> <output_json> [suffix=hskmjlog|xml]\n"
             << "  " << argv[0] << " stats_ura_turn <turn> <output_json> <input_dir> [input_dir ...]\n";
        return -1;
    }

    string mode = argv[1];

    if (mode == "preprocess") {
        if (argc < 4) {
            cerr << "Error: preprocess mode requires input_dir and output_dir.\n";
            return -1;
        }
        string input_dir = argv[2];
        string output_dir = argv[3];
        bool is_check = false;   // 默认值
        if (argc >= 5) {
            string check_str = argv[4];
            if (check_str == "true" || check_str == "1") {
                is_check = true;
            } else if (check_str == "false" || check_str == "0") {
                is_check = false;
            } else {
                cerr << "Error: check parameter must be true or false.\n";
                return -1;
            }
        }

        // 校验输入目录合法性
        fs::path input_path(input_dir);
        if (!fs::exists(input_path) || !fs::is_directory(input_path)) {
            cerr << "Error: input directory does not exist or is not a directory: " << input_dir << endl;
            return -1;
        }

        if (!convert_xml_to_hskmjlog(input_dir, output_dir, is_check)) {
            cerr << "Error occurs in convert_xml_to_hskmjlog." << endl;
            return -1;
        }
    }
    else if (mode == "stats") {
        if (argc < 4) {
            cerr << "Error: stats mode requires input_dir and output_json.\n";
            return -1;
        }
        string input_dir = argv[2];
        string output_json = argv[3];
        string suffix = "hskmjlog";  // 默认值
        if (argc >= 5) {
            suffix = argv[4];
        }

        if (!(suffix == "hskmjlog" || suffix == "xml")) {
            cerr << "Error suffix: " << suffix << " in mode stats" << endl;
            return -1;
        }

        // 校验输入目录合法性
        fs::path input_path(input_dir);
        if (!fs::exists(input_path) || !fs::is_directory(input_path)) {
            cerr << "Error: input directory does not exist or is not a directory: " << input_dir << endl;
            return -1;
        }

        auto container = load_main_data(vector<string>{input_dir}, "." + suffix);
        ten_pai_check_preprocess();
        do_stats_algorithm(container, output_json);
    }
    else if (mode == "stats_ura_turn") {
        if (argc < 5) {
            cerr << "Error: stats_ura_turn requires <turn> <output_json> <input_dir> [input_dir ...].\n";
            return -1;
        }
        int turn_int = 0;
        try {
            turn_int = stoi(argv[2]);
        } catch (const exception &) {
            turn_int = 0;
        }
        if (turn_int < 1 || turn_int > 12) {
            cerr << "Error: turn must be in [1, 12]: " << argv[2] << endl;
            return -1;
        }
        const uint8_t richi_turn = static_cast<uint8_t>(turn_int);
        const string output_json = argv[3];

        vector<string> input_dirs;
        for (int i = 4; i < argc; ++ i) {
            fs::path input_path(argv[i]);
            if (!fs::exists(input_path) || !fs::is_directory(input_path)) {
                cerr << "Error: input directory does not exist: " << argv[i] << endl;
                return -1;
            }
            input_dirs.emplace_back(argv[i]);
        }
        auto container = load_main_data(input_dirs, ".hskmjlog");

        auto ura_start = steady_clock::now();
        ten_pai_check_preprocess();
        JsonContainer jsonContainer;
        jsonContainer.add_data("stats_richi_target_ura", JsonOutputDataType::RICHI_TARGET_STAT,
                               Hasaki::stats_richi_target_ura_turn(container, richi_turn));
        jsonContainer.add_data("stats_richi_target_ura_wait_type", JsonOutputDataType::RICHI_TARGET_WAIT_TYPE_STAT,
                               Hasaki::stats_richi_target_ura_wait_type_turn(container, richi_turn));
        auto ura_end = steady_clock::now();
        auto ura_us = duration_cast<microseconds>(ura_end - ura_start).count();

        cout << "stats_ura_turn success. turn: " << turn_int
             << ", time: " << (ura_us / 1'000'000.0) << "s" << endl;

        if (!write_json_file(jsonContainer, output_json)) {
            return -1;
        }
    }
    else {
        cerr << "Unknown mode: " << mode << endl;
        return -1;
    }

    return 0;
}