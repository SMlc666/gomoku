#ifndef GOMOKU_GAME_H
#define GOMOKU_GAME_H

#include <map>
#include <random>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

// --- AI 评估分数常量 (重构后) ---
// 分数的设计需要让AI能够区分不同棋型的优先级
const int SCORE_FIVE = 200000;        // 成五 (最高优先级)
const int SCORE_FOUR_LIVE = 20000;    // 活四
const int SCORE_FOUR_THREE = 18000;   // 四三组合 (必胜)
const int SCORE_DOUBLE_THREE = 16000; // 双三组合 (必胜)
const int SCORE_FOUR_RUSH = 4000;     // 冲四
const int SCORE_THREE_LIVE = 2000;    // 活三
const int SCORE_THREE_SLEEP = 200;    // 眠三
const int SCORE_TWO_LIVE = 100;       // 活二
const int SCORE_TWO_SLEEP = 10;       // 眠二
const int SCORE_ONE_LIVE = 1;         // 活一
const double DEFENSE_WEIGHT = 2.0;    // 防守权重

// --- AI 搜索参数 ---
const int MAX_SEARCH_DEPTH = 8;    // 迭代加深的最大深度
const int LMR_DEPTH_THRESHOLD = 3; // 应用LMR的深度阈值
const int LMR_MOVE_THRESHOLD = 3;  // 应用LMR的移动索引阈值
const int LMR_REDUCTION = 1;       // LMR的深度削减值
const int VCT_MAX_DEPTH = 10;      // VCT搜索的最大深度

// 定义棋盘大小
const int BOARD_SIZE = 15;

// 定义棋子类型
enum class Player { NONE = 0, BLACK = 1, WHITE = 2 };

// 定义游戏模式
enum class GameMode {
  PVP, // Player vs Player
  PVE  // Player vs Environment (AI)
};

// 定义游戏状态
enum class GameState { PLAYING, GAME_OVER };

// 定义一个点
struct Point {
  int row;
  int col;
};

// 定义一步棋
struct Move {
  Point point;
  Player player;
};

// 用于启发式排序的结构体
struct MoveScore {
  Point point;
  int score;
};

// AI调试信息
struct AIDebugInfo {
  Point point;
  int score;
};

// 历史评估记录
struct EvaluationEntry {
  int black_score;
  int white_score;
};

// 置换表条目
enum class HashEntryFlag { EXACT, LOWER_BOUND, UPPER_BOUND };
struct TranspositionEntry {
  unsigned long long hash;
  int depth;
  int score;
  HashEntryFlag flag;
};

// 定义棋形及其分数
struct Pattern {
  std::string
      shape; // e.g., "OXXXX_", X for player, O for opponent, _ for empty
  int score;
};

class GomokuGame {
public:
  GomokuGame();

  // --- 游戏控制接口 ---
  void start_game(const std::string &mode, const std::string &player_color_str);
  void set_board(const std::vector<std::vector<int>>& new_board, const std::string& next_player_str);
  bool make_move(int row, int col);
  bool undo_move();

  // --- 数据获取接口 ---
  std::vector<std::vector<int>> get_board() const;
  std::string get_current_turn() const;
  bool is_game_over() const;
  std::string get_winner() const;
  std::vector<Point> get_winning_line() const;
  Move get_last_move() const;
  std::vector<Move> get_move_history() const;
  std::vector<AIDebugInfo> get_ai_debug_info() const;
  std::vector<EvaluationEntry> get_evaluation_history() const;
  void trigger_ai_move();

private:
  // --- 内部状态 ---
  Player board[BOARD_SIZE][BOARD_SIZE];
  std::stack<Move> move_history;
  Player current_player;
  GameMode game_mode;
  GameState game_state;
  Player human_player; // 在PVE模式下，人类玩家执棋颜色
  Player winner;
  std::vector<Point> winning_line;
  std::vector<EvaluationEntry> evaluation_history;
  std::map<int, int> black_pattern_counts;
  std::map<int, int> white_pattern_counts;

  // --- Zobrist & Transposition Table ---
  unsigned long long zobrist_table[BOARD_SIZE][BOARD_SIZE][3];
  unsigned long long current_hash;
  std::unordered_map<unsigned long long, TranspositionEntry>
      transposition_table;
  void init_zobrist();

  // --- 内部逻辑 ---
  void reset_board();
  bool check_win(int row, int col);
  void switch_player();
  Player get_opponent(Player player) const;

  // --- AI 相关 ---
  std::vector<AIDebugInfo> last_ai_debug_info;
  Move find_best_move();
  int negamax(int depth, int alpha, int beta);
  int evaluate_board();
  void evaluate_line(const std::vector<Player> &line, Player player,
                     std::map<int, int> &patterns);
  int get_player_score(Player player) const;
  int heuristic_evaluate(const Point &point, Player player);
  std::vector<Point> generate_moves(int move_limit = 0);
  void update_patterns_around(int row, int col, int sign);
  void update_line_patterns(const std::vector<Player> &line, int sign);
  int calculate_score_from_patterns(
      const std::map<int, int> &player_patterns,
      const std::map<int, int> &opponent_patterns) const;
  static const std::vector<Pattern> pattern_library;

  // --- VCT/VCF Search ---
  enum class VCTResult { WIN, LOSS, UNKNOWN };
  std::unordered_map<unsigned long long, VCTResult> vct_transposition_table;
  bool find_vct_move(Move &vct_move);
  bool find_vcf_move(Move &vcf_move);
  VCTResult solve_vct(Player player, int depth);
  VCTResult solve_vcf(Player player, int depth);
  std::vector<Point> find_threats(Player player, bool vcf_only = false);
  std::vector<Point> get_defenses(const Point &threat_point, Player player);
  void get_line_in_direction(int r, int c, int dr, int dc,
                             std::vector<Player> &line) const;

  // --- Pattern Hashing Optimization ---
  static std::unordered_map<unsigned long long, int> pattern_hash_map;
  static bool pattern_hashes_initialized;
  static void init_pattern_hashes();
};

#endif // GOMOKU_GAME_H