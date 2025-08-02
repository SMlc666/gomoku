#include "GomokuGame.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>

// --- Pattern Library Definition ---
// The library is sorted by pattern length (descending), then score
// (descending). This ensures that longer, more valuable patterns are matched
// first.
const std::vector<Pattern> GomokuGame::pattern_library = {
    // --- Length 7 ---
    {"___X___", SCORE_ONE_LIVE}, // 活一

    // --- Length 6 ---
    {"_XXXX_", SCORE_FOUR_LIVE},  // 活四
    {"_XXXXO", SCORE_FOUR_RUSH},  // 冲四 (blocked on one side)
    {"OXXXX_", SCORE_FOUR_RUSH},  // 冲四 (blocked on one side)
    {"_X_XX_", SCORE_THREE_LIVE}, // 活三
    {"_XX_X_", SCORE_THREE_LIVE}, // 活三
    {"_X__X_", SCORE_TWO_LIVE},   // 活二
    {"___XXO", SCORE_TWO_SLEEP},  // 眠二
    {"OXX___", SCORE_TWO_SLEEP},  // 眠二
    {"_X_X_O", SCORE_TWO_SLEEP},  // 眠二
    {"OX_X__", SCORE_TWO_SLEEP},  // 眠二
    {"__X_XO", SCORE_TWO_SLEEP},  // 眠二
    {"_XX__O", SCORE_TWO_SLEEP},  // 眠二
    {"O__XX_", SCORE_TWO_SLEEP},  // 眠二

    // --- Length 5 ---
    {"XXXXX", SCORE_FIVE},        // 成五
    {"XX_XX", SCORE_FOUR_RUSH},   // 冲四 (gap in middle)
    {"X_XXX", SCORE_FOUR_RUSH},   // 冲四 (gap in middle)
    {"XXX_X", SCORE_FOUR_RUSH},   // 冲四 (gap in middle, reverse of X_XXX)
    {"_XXX_", SCORE_THREE_LIVE},  // 活三
    {"_XXXO", SCORE_THREE_SLEEP}, // 眠三
    {"OXXX_", SCORE_THREE_SLEEP}, // 眠三
    {"X__XX", SCORE_THREE_SLEEP}, // 眠三
    {"XX__X", SCORE_THREE_SLEEP}, // 眠三 (reverse of X__XX)
    {"__XX__", SCORE_TWO_LIVE},   // 活二
    {"_X_X_", SCORE_TWO_LIVE},    // 活二
};

// --- Pattern Hashing Optimization ---
std::unordered_map<unsigned long long, int> GomokuGame::pattern_hash_map;
bool GomokuGame::pattern_hashes_initialized = false;

void GomokuGame::init_pattern_hashes() {
  if (pattern_hashes_initialized)
    return;

  for (const auto &p : pattern_library) {
    unsigned long long hash_val = 0;
    // 'X' is player, 'O' is opponent, '_' is empty. We use a base-3 encoding.
    for (char c : p.shape) {
      int piece_val = (c == 'X') ? 1 : (c == 'O') ? 2 : 0;
      hash_val = hash_val * 3 + piece_val;
    }
    pattern_hash_map[hash_val] = p.score;
  }
  pattern_hashes_initialized = true;
}

// --- 构造函数和初始化 ---

GomokuGame::GomokuGame() {
  init_pattern_hashes();
  init_zobrist();
  start_game("pvp", "black");
}

void GomokuGame::init_zobrist() {
  std::mt19937_64 engine(std::random_device{}());
  std::uniform_int_distribution<unsigned long long> dist;
  for (int i = 0; i < BOARD_SIZE; ++i) {
    for (int j = 0; j < BOARD_SIZE; ++j) {
      zobrist_table[i][j][0] = 0;            // Player::NONE
      zobrist_table[i][j][1] = dist(engine); // Player::BLACK
      zobrist_table[i][j][2] = dist(engine); // Player::WHITE
    }
  }
  current_hash = 0;
}

void GomokuGame::reset_board() {
  for (int i = 0; i < BOARD_SIZE; ++i) {
    for (int j = 0; j < BOARD_SIZE; ++j) {
      board[i][j] = Player::NONE;
    }
  }
  while (!move_history.empty()) {
    move_history.pop();
  }
  winning_line.clear();
  game_state = GameState::PLAYING;
  current_player = Player::BLACK;
  winner = Player::NONE;
  current_hash = 0;
  transposition_table.clear();
  vct_transposition_table.clear();
  evaluation_history.clear();
  black_pattern_counts.clear();
  white_pattern_counts.clear();
}

void GomokuGame::start_game(const std::string &mode,
                            const std::string &player_color_str) {
  reset_board();
  game_mode = (mode == "pve") ? GameMode::PVE : GameMode::PVP;
  if (game_mode == GameMode::PVE) {
    human_player =
        (player_color_str == "white") ? Player::WHITE : Player::BLACK;
  } else {
    human_player = Player::NONE; // PVP模式下无所谓
  }

  // 如果是PVE模式且AI执黑，则AI先手
  if (game_mode == GameMode::PVE && current_player == Player::BLACK &&
      human_player == Player::WHITE) {
    trigger_ai_move();
  }
}

void GomokuGame::set_board(const std::vector<std::vector<int>>& new_board, const std::string& next_player_str) {
    reset_board();
    current_hash = 0;
    for (int i = 0; i < BOARD_SIZE; ++i) {
        for (int j = 0; j < BOARD_SIZE; ++j) {
            board[i][j] = static_cast<Player>(new_board[i][j]);
            if (board[i][j] != Player::NONE) {
                current_hash ^= zobrist_table[i][j][static_cast<int>(board[i][j])];
            }
        }
    }
    current_player = (next_player_str == "white") ? Player::WHITE : Player::BLACK;
    
    // After setting the board, we need to fully re-evaluate all patterns
    black_pattern_counts.clear();
    white_pattern_counts.clear();
    int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};
    for (int i = 0; i < BOARD_SIZE; ++i) {
        for (int j = 0; j < BOARD_SIZE; ++j) {
             for (auto &dir : directions) {
                std::vector<Player> line;
                get_line_in_direction(i, j, dir[0], dir[1], line);
                if (line.size() >= 5) {
                    update_line_patterns(line, 1);
                }
            }
        }
    }
}

// --- 游戏核心逻辑 ---

void GomokuGame::trigger_ai_move() {
  if (game_state != GameState::PLAYING || current_player == human_player) {
    return;
  }

  Move ai_move = find_best_move();
  if (ai_move.point.row != -1) {
    // 在应用AI移动之前，先更新模式
    update_patterns_around(ai_move.point.row, ai_move.point.col, -1);
    current_hash ^= zobrist_table[ai_move.point.row][ai_move.point.col]
                                 [static_cast<int>(current_player)];

    board[ai_move.point.row][ai_move.point.col] = current_player;
    move_history.push(ai_move);

    // 应用AI移动之后，再次更新模式
    update_patterns_around(ai_move.point.row, ai_move.point.col, 1);

    if (check_win(ai_move.point.row, ai_move.point.col)) {
      game_state = GameState::GAME_OVER;
      winner = current_player;
    } else {
      switch_player();
    }
    evaluation_history.push_back(
        {get_player_score(Player::BLACK), get_player_score(Player::WHITE)});
  }
}

bool GomokuGame::make_move(int row, int col) {
  if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE ||
      board[row][col] != Player::NONE || game_state == GameState::GAME_OVER) {
    return false;
  }

  // 1. 人类玩家落子
  // Incremental evaluation: subtract old patterns
  update_patterns_around(row, col, -1);
  current_hash ^= zobrist_table[row][col][static_cast<int>(current_player)];
  board[row][col] = current_player;
  move_history.push({{row, col}, current_player});
  // Incremental evaluation: add new patterns
  update_patterns_around(row, col, 1);

  evaluation_history.push_back(
      {get_player_score(Player::BLACK), get_player_score(Player::WHITE)});

  if (check_win(row, col)) {
    game_state = GameState::GAME_OVER;
    winner = current_player;
    return true;
  } else {
    switch_player();
  }

  // 2. 如果是PVE模式，轮到AI落子
  if (game_mode == GameMode::PVE && game_state == GameState::PLAYING) {
    trigger_ai_move();
  }

  return true;
}

bool GomokuGame::undo_move() {
  if (move_history.empty()) {
    return false;
  }

  int steps_to_undo =
      (game_mode == GameMode::PVE && move_history.size() > 1) ? 2 : 1;

  for (int i = 0; i < steps_to_undo; ++i) {
    if (move_history.empty())
      break;
    Move last_move = move_history.top();
    move_history.pop();
    // Incremental evaluation: subtract old patterns before undoing the move
    update_patterns_around(last_move.point.row, last_move.point.col, -1);

    board[last_move.point.row][last_move.point.col] = Player::NONE;
    current_hash ^= zobrist_table[last_move.point.row][last_move.point.col]
                                 [static_cast<int>(last_move.player)];

    // Incremental evaluation: add new patterns after undoing the move
    update_patterns_around(last_move.point.row, last_move.point.col, 1);
    current_player = last_move.player;
    if (!evaluation_history.empty()) {
      evaluation_history.pop_back();
    }
  }

  game_state = GameState::PLAYING;
  winner = Player::NONE;
  winning_line.clear();

  return true;
}

void GomokuGame::switch_player() {
  current_player =
      (current_player == Player::BLACK) ? Player::WHITE : Player::BLACK;
}

// --- 数据获取 ---

std::vector<std::vector<int>> GomokuGame::get_board() const {
  std::vector<std::vector<int>> int_board(BOARD_SIZE,
                                          std::vector<int>(BOARD_SIZE));
  for (int i = 0; i < BOARD_SIZE; ++i) {
    for (int j = 0; j < BOARD_SIZE; ++j) {
      int_board[i][j] = static_cast<int>(board[i][j]);
    }
  }
  return int_board;
}

std::string GomokuGame::get_current_turn() const {
  return (current_player == Player::BLACK) ? "black" : "white";
}

bool GomokuGame::is_game_over() const {
  return game_state == GameState::GAME_OVER;
}

std::string GomokuGame::get_winner() const {
  if (winner == Player::BLACK)
    return "black";
  if (winner == Player::WHITE)
    return "white";
  return "none";
}

std::vector<Point> GomokuGame::get_winning_line() const { return winning_line; }

Move GomokuGame::get_last_move() const {
  if (move_history.empty()) {
    return {{-1, -1}, Player::NONE};
  }
  return move_history.top();
}

std::vector<Move> GomokuGame::get_move_history() const {
  std::stack<Move> temp_stack = move_history;
  std::vector<Move> history_vec;
  while (!temp_stack.empty()) {
    history_vec.push_back(temp_stack.top());
    temp_stack.pop();
  }
  std::reverse(history_vec.begin(), history_vec.end());
  return history_vec;
}

std::vector<AIDebugInfo> GomokuGame::get_ai_debug_info() const {
  return last_ai_debug_info;
}

Player GomokuGame::get_opponent(Player player) const {
  return (player == Player::BLACK) ? Player::WHITE : Player::BLACK;
}

std::vector<EvaluationEntry> GomokuGame::get_evaluation_history() const {
  return evaluation_history;
}

// --- 胜负判断 ---

bool GomokuGame::check_win(int row, int col) {
  Player p = board[row][col];
  if (p == Player::NONE)
    return false;

  int directions[4][2] = {
      {1, 0}, {0, 1}, {1, 1}, {1, -1}}; // 垂直, 水平, 右斜, 左斜

  for (auto &dir : directions) {
    int count = 1;
    std::vector<Point> line;
    line.push_back({row, col});

    // 向正方向搜索
    for (int i = 1; i < 5; ++i) {
      int r = row + i * dir[0];
      int c = col + i * dir[1];
      if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE &&
          board[r][c] == p) {
        count++;
        line.push_back({r, c});
      } else {
        break;
      }
    }

    // 向反方向搜索
    for (int i = 1; i < 5; ++i) {
      int r = row - i * dir[0];
      int c = col - i * dir[1];
      if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE &&
          board[r][c] == p) {
        count++;
        line.push_back({r, c});
      } else {
        break;
      }
    }

    if (count >= 5) {
      winning_line = line;
      return true;
    }
  }
  return false;
}

// --- AI 实现 ---

Move GomokuGame::find_best_move() {
  last_ai_debug_info.clear();
  Move best_move = {{-1, -1}, Player::NONE};
  Player ai_player = current_player;
  Player opponent = get_opponent(ai_player);
  const auto time_limit = std::chrono::seconds(5); // AI思考时间限制
  auto start_time = std::chrono::steady_clock::now();

  // --- 1. VCF/VCT Search (Highest Priority) ---
  // 1a. Check for AI's VCF win
  Move vcf_move;
  if (find_vcf_move(vcf_move)) {
    std::cout << "AI found a VCF win. Move: (" << vcf_move.point.row << ", "
              << vcf_move.point.col << ")" << std::endl;
    return vcf_move;
  }
  // 1b. Defend against opponent's VCF
  switch_player();
  if (find_vcf_move(vcf_move)) {
    switch_player();
    std::cout << "AI defending against opponent's VCF. Defense move: ("
              << vcf_move.point.row << ", " << vcf_move.point.col << ")"
              << std::endl;
    return {vcf_move.point, ai_player};
  }
  switch_player();

  // 1c. Check for AI's VCT win
  Move vct_move;
  if (find_vct_move(vct_move)) {
    std::cout << "AI found a VCT win. Move: (" << vct_move.point.row << ", "
              << vct_move.point.col << ")" << std::endl;
    return vct_move;
  }

  // 1d. Defend against opponent's VCT
  switch_player(); // Temporarily switch to opponent's perspective
  if (find_vct_move(vct_move)) {
    switch_player(); // Switch back
    std::cout << "AI defending against opponent's VCT. Defense move: ("
              << vct_move.point.row << ", " << vct_move.point.col << ")"
              << std::endl;
    return {vct_move.point, ai_player};
  }
  switch_player(); // Switch back to AI's perspective

  // --- 2. Pre-search checks for immediate threats and opportunities ---
  // This is a more robust check than the previous version.
  // It evaluates the immediate score of each potential move for both players.
  auto moves = generate_moves(0); // Generate all reasonable moves
  Move best_offensive_move = {{-1, -1}, Player::NONE};
  Move best_defensive_move = {{-1, -1}, Player::NONE};
  int max_offensive_score = -1;
  int max_defensive_score = -1;

  for (const auto &move_point : moves) {
    // Check offensive move
    int offensive_score = heuristic_evaluate(move_point, ai_player);
    if (offensive_score > max_offensive_score) {
      max_offensive_score = offensive_score;
      best_offensive_move = {move_point, ai_player};
    }

    // Check defensive move (what score the opponent gets if they play here)
    int defensive_score = heuristic_evaluate(move_point, opponent);
    if (defensive_score > max_defensive_score) {
      max_defensive_score = defensive_score;
      best_defensive_move = {move_point, ai_player}; // Note: move is for AI
    }
  }

  // Decision logic based on scores
  // If AI can win in one move, do it.
  if (max_offensive_score >= SCORE_FIVE) {
    return best_offensive_move;
  }
  // If opponent can win in one move, block it.
  if (max_defensive_score >= SCORE_FIVE) {
    return best_defensive_move;
  }
  // If AI can make a live four, do it.
  if (max_offensive_score >= SCORE_FOUR_LIVE) {
      return best_offensive_move;
  }
  // If AI can make a rush four and a live three (a common winning pattern)
  if (max_offensive_score >= SCORE_FOUR_THREE) {
      return best_offensive_move;
  }
  // If opponent can make a live four, block it. This is a high priority defense.
  if (max_defensive_score >= SCORE_FOUR_LIVE) {
    return best_defensive_move;
  }
    // If opponent has a four-three threat, AI must defend.
  if (max_defensive_score >= SCORE_FOUR_THREE) {
      return best_defensive_move;
  }
  // If opponent has a double-three threat, AI must defend.
  if (max_defensive_score >= SCORE_DOUBLE_THREE) {
      return best_defensive_move;
  }

  // --- 3. Iterative Deepening Negamax Search ---
  for (int depth = 1; depth <= MAX_SEARCH_DEPTH; ++depth) {
    int best_score_this_iteration = -1e9;
    Move best_move_this_iteration = {{-1, -1}, Player::NONE};

    // 根节点的候选步列表
    auto root_moves = generate_moves(20);
    if (root_moves.empty())
      break;

    int move_idx = 0;
    for (const auto &move_point : root_moves) {
      // 执行走法
      update_patterns_around(move_point.row, move_point.col, -1);
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(ai_player)];
      board[move_point.row][move_point.col] = ai_player;
      update_patterns_around(move_point.row, move_point.col, 1);
      switch_player();

      int score;
      // PVS: 对第一个节点使用全窗口搜索
      if (move_idx == 0) {
        score = -negamax(depth - 1, -1e9, 1e9);
      } else {
        // PVS: 对后续节点使用零窗口搜索
        score = -negamax(depth - 1, -best_score_this_iteration - 1,
                         -best_score_this_iteration);
        // 如果零窗口搜索失败，说明这个节点可能更好，需要用全窗口重搜
        if (score > best_score_this_iteration) {
          score = -negamax(depth - 1, -1e9, -best_score_this_iteration);
        }
      }

      // 撤销走法
      switch_player();
      update_patterns_around(move_point.row, move_point.col, -1);
      board[move_point.row][move_point.col] = Player::NONE;
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(ai_player)];
      update_patterns_around(move_point.row, move_point.col, 1);

      if (score > best_score_this_iteration) {
        best_score_this_iteration = score;
        best_move_this_iteration = {move_point, ai_player};
      }

      if (depth == MAX_SEARCH_DEPTH) { // 只记录最深层的调试信息
        last_ai_debug_info.push_back({{move_point.row, move_point.col}, score});
      }
      move_idx++;

      auto current_time = std::chrono::steady_clock::now();
      if (std::chrono::duration_cast<std::chrono::seconds>(
              current_time - start_time) >= time_limit) {
        break;
      }
    }

    if (best_move_this_iteration.point.row != -1) {
      best_move = best_move_this_iteration;
    }

    auto current_time = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::seconds>(
            current_time - start_time) >= time_limit) {
      std::cout << "Time limit reached at depth " << depth << std::endl;
      break;
    }
  }

  if (best_move.point.row == -1) {
    auto final_moves = generate_moves();
    if (!final_moves.empty()) {
      return {final_moves[0], ai_player};
    }
  }

  return best_move;
}

int GomokuGame::negamax(int depth, int alpha, int beta) {
  // --- 置换表查询 ---
  auto it = transposition_table.find(current_hash);
  if (it != transposition_table.end() && it->second.depth >= depth) {
    if (it->second.flag == HashEntryFlag::EXACT)
      return it->second.score;
    if (it->second.flag == HashEntryFlag::LOWER_BOUND)
      alpha = std::max(alpha, it->second.score);
    else if (it->second.flag == HashEntryFlag::UPPER_BOUND)
      beta = std::min(beta, it->second.score);
    if (alpha >= beta)
      return it->second.score;
  }

  // --- 终止条件 ---
  if (depth == 0 || is_game_over()) {
    return evaluate_board();
  }

  // --- 动态候选步生成 ---
  int move_limit = 0;
  if (depth >= 6)
    move_limit = 20;
  else if (depth >= 4)
    move_limit = 12;
  else
    move_limit = 7;
  auto moves = generate_moves(move_limit);
  if (moves.empty())
    return evaluate_board();

  int best_score = -1e9;
  HashEntryFlag flag = HashEntryFlag::UPPER_BOUND;
  Player player_to_move = current_player;
  int move_idx = 0;

  for (const auto &move_point : moves) {
    // --- 执行走法 ---
    update_patterns_around(move_point.row, move_point.col, -1);
    current_hash ^= zobrist_table[move_point.row][move_point.col]
                                 [static_cast<int>(player_to_move)];
    board[move_point.row][move_point.col] = player_to_move;
    update_patterns_around(move_point.row, move_point.col, 1);
    switch_player();

    int score;
    // --- LMR (Late Move Reduction) ---
    if (depth >= LMR_DEPTH_THRESHOLD && move_idx >= LMR_MOVE_THRESHOLD) {
      score = -negamax(depth - 1 - LMR_REDUCTION, -alpha - 1, -alpha);
    } else {
      score = 1e9 + 7; // 确保不满足下面的if条件，正常执行PVS
    }

    // --- PVS (Principal Variation Search) ---
    if (score > alpha) {
      // LMR搜索失败或未执行LMR，进行PVS搜索
      if (move_idx == 0) { // 第一个节点，全窗口搜索
        score = -negamax(depth - 1, -beta, -alpha);
      } else { // 后续节点，先零窗口，失败再全窗口
        score = -negamax(depth - 1, -alpha - 1, -alpha);
        if (score > alpha && score < beta) {
          score = -negamax(depth - 1, -beta, -alpha);
        }
      }
    }

    // --- 撤销走法 ---
    switch_player();
    update_patterns_around(move_point.row, move_point.col, -1);
    board[move_point.row][move_point.col] = Player::NONE;
    current_hash ^= zobrist_table[move_point.row][move_point.col]
                                 [static_cast<int>(player_to_move)];
    update_patterns_around(move_point.row, move_point.col, 1);

    // --- 更新alpha-beta值 ---
    if (score > best_score) {
      best_score = score;
    }
    if (score > alpha) {
      alpha = score;
      flag = HashEntryFlag::EXACT;
    }
    if (alpha >= beta) {
      flag = HashEntryFlag::LOWER_BOUND;
      best_score = alpha;
      break; // Beta截断
    }
    move_idx++;
  }

  transposition_table[current_hash] = {current_hash, depth, best_score, flag};
  return best_score;
}

int GomokuGame::evaluate_board() {
  // NegaMax评估函数返回相对于当前玩家的分数
  // 乘以一个权重来优先考虑防守
  return get_player_score(current_player) -
         static_cast<int>(get_player_score(get_opponent(current_player)) *
                          DEFENSE_WEIGHT);
}

int GomokuGame::get_player_score(Player player) const {
  if (player == Player::BLACK) {
    return calculate_score_from_patterns(black_pattern_counts,
                                         white_pattern_counts);
  } else {
    return calculate_score_from_patterns(white_pattern_counts,
                                         black_pattern_counts);
  }
}

void GomokuGame::update_patterns_around(int row, int col, int sign) {
  // This function updates the pattern counts incrementally by analyzing the
  // four full lines passing through the given point.
  int directions[4][2] = {
      {1, 0}, // Vertical
      {0, 1}, // Horizontal
      {1, 1}, // Diagonal
      {1, -1} // Diagonal
  };

  for (auto &dir : directions) {
    std::vector<Player> line;
    int dr = dir[0];
    int dc = dir[1];

    if (dr == 1 && dc == 0) { // Vertical
      for (int i = 0; i < BOARD_SIZE; ++i)
        line.push_back(board[i][col]);
    } else if (dr == 0 && dc == 1) { // Horizontal
      for (int i = 0; i < BOARD_SIZE; ++i)
        line.push_back(board[row][i]);
    } else if (dr == 1 && dc == 1) { // Main Diagonal (\)
      int k = std::min(row, col);
      int r_start = row - k;
      int c_start = col - k;
      for (int i = 0; r_start + i < BOARD_SIZE && c_start + i < BOARD_SIZE;
           ++i) {
        line.push_back(board[r_start + i][c_start + i]);
      }
    } else { // Anti-Diagonal (/)
      int k = std::min(row, BOARD_SIZE - 1 - col);
      int r_start = row - k;
      int c_start = col + k;
      for (int i = 0; r_start + i < BOARD_SIZE && c_start - i >= 0; ++i) {
        line.push_back(board[r_start + i][c_start - i]);
      }
    }

    if (line.size() >= 5) {
      update_line_patterns(line, sign);
    }
  }
}

void GomokuGame::update_line_patterns(const std::vector<Player> &line,
                                      int sign) {
  // This helper function evaluates a single line and updates the global pattern
  // counts. 'sign' is +1 for adding patterns, -1 for removing them.
  std::map<int, int> line_black_patterns, line_white_patterns;

  // Evaluate patterns for both players using the new accurate function.
  evaluate_line(line, Player::BLACK, line_black_patterns);
  evaluate_line(line, Player::WHITE, line_white_patterns);

  for (auto const &[pattern, count] : line_black_patterns) {
    black_pattern_counts[pattern] += count * sign;
  }
  for (auto const &[pattern, count] : line_white_patterns) {
    white_pattern_counts[pattern] += count * sign;
  }
}

void GomokuGame::evaluate_line(const std::vector<Player> &line, Player player,
                               std::map<int, int> &patterns) {
  const int line_size = line.size();
  if (line_size < 5)
    return;
  Player opponent = get_opponent(player);

  // This vector tracks if a position is already part of a longer, matched
  // pattern. This ensures we don't count a "live three" inside a "live four".
  std::vector<bool> pos_matched(line_size, false);
  std::vector<int> pattern_lengths = {7, 6, 5};

  for (int len : pattern_lengths) {
    if (line_size < len)
      continue;

    unsigned long long power_of_3 = 1;
    for (int i = 0; i < len - 1; ++i) {
      power_of_3 *= 3;
    }

    unsigned long long current_hash = 0;
    // Calculate hash for the first window of size 'len'
    for (int i = 0; i < len; ++i) {
      Player p = line[i];
      int piece_val = (p == player) ? 1 : (p == opponent) ? 2 : 0;
      current_hash = current_hash * 3 + piece_val;
    }

    // Use rolling hash to check all segments of size 'len'
    for (int i = 0; i <= line_size - len; ++i) {
      // Check if any part of this segment has been matched by a longer pattern
      bool is_sub_pattern = false;
      for (int k = 0; k < len; ++k) {
        if (pos_matched[i + k]) {
          is_sub_pattern = true;
          break;
        }
      }

      if (!is_sub_pattern) {
        auto it = pattern_hash_map.find(current_hash);
        if (it != pattern_hash_map.end()) {
          patterns[it->second]++;
          // Mark these positions as matched
          for (int k = 0; k < len; ++k) {
            pos_matched[i + k] = true;
          }
        }
      }

      // Roll the hash to the next position
      if (i + len < line_size) {
        // Subtract the old piece
        Player old_p = line[i];
        int old_val = (old_p == player) ? 1 : (old_p == opponent) ? 2 : 0;
        current_hash -= old_val * power_of_3;

        // Add the new piece
        Player new_p = line[i + len];
        int new_val = (new_p == player) ? 1 : (new_p == opponent) ? 2 : 0;
        current_hash = current_hash * 3 + new_val;
      }
    }
  }
}
int GomokuGame::heuristic_evaluate(const Point &point, Player player) {
  // This function calculates a heuristic score for a potential move by
  // analyzing the full lines that would be formed.
  int total_score = 0;
  Player opponent = get_opponent(player);
  int directions[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};

  auto calculate_line_score = [&](Player p) {
    int score = 0;
    board[point.row][point.col] = p; // Temporarily make the move
    for (auto &dir : directions) {
      std::vector<Player> line;
      int dr = dir[0];
      int dc = dir[1];

      if (dr == 1 && dc == 0) { // Vertical
        for (int i = 0; i < BOARD_SIZE; ++i)
          line.push_back(board[i][point.col]);
      } else if (dr == 0 && dc == 1) { // Horizontal
        for (int i = 0; i < BOARD_SIZE; ++i)
          line.push_back(board[point.row][i]);
      } else if (dr == 1 && dc == 1) { // Main Diagonal (\)
        int k = std::min(point.row, point.col);
        int r_start = point.row - k;
        int c_start = point.col - k;
        for (int i = 0; r_start + i < BOARD_SIZE && c_start + i < BOARD_SIZE;
             ++i) {
          line.push_back(board[r_start + i][c_start + i]);
        }
      } else { // Anti-Diagonal (/)
        int k = std::min(point.row, BOARD_SIZE - 1 - point.col);
        int r_start = point.row - k;
        int c_start = point.col + k;
        for (int i = 0; r_start + i < BOARD_SIZE && c_start - i >= 0; ++i) {
          line.push_back(board[r_start + i][c_start - i]);
        }
      }

      if (line.size() >= 5) {
        std::map<int, int> patterns;
        evaluate_line(line, p, patterns);
        for (auto const &[pat_score, count] : patterns) {
          score += pat_score * count;
        }
      }
    }
    return score;
  };

  // The final score is a combination of offense and defense.
  // A 0.9 factor for defense can sometimes be useful, but 1.0 is standard.
  total_score = calculate_line_score(player) + calculate_line_score(opponent);

  // Restore the board
  board[point.row][point.col] = Player::NONE;

  return total_score;
}

std::vector<Point> GomokuGame::generate_moves(int move_limit) {
  if (move_history.empty()) {
    return {{BOARD_SIZE / 2, BOARD_SIZE / 2}};
  }

  std::vector<Point> candidates;
  std::vector<std::vector<bool>> is_candidate(
      BOARD_SIZE, std::vector<bool>(BOARD_SIZE, false));

  // 1. 生成候选步
  for (int i = 0; i < BOARD_SIZE; ++i) {
    for (int j = 0; j < BOARD_SIZE; ++j) {
      if (board[i][j] != Player::NONE) {
        for (int dx = -2; dx <= 2; ++dx) {
          for (int dy = -2; dy <= 2; ++dy) {
            if (dx == 0 && dy == 0)
              continue;
            int r = i + dx;
            int c = j + dy;
            if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE &&
                board[r][c] == Player::NONE && !is_candidate[r][c]) {
              candidates.push_back({r, c});
              is_candidate[r][c] = true;
            }
          }
        }
      }
    }
  }

  if (candidates.empty()) {
    for (int i = 0; i < BOARD_SIZE; ++i) {
      for (int j = 0; j < BOARD_SIZE; ++j) {
        if (board[i][j] == Player::NONE)
          candidates.push_back({i, j});
      }
    }
  }

  // 2. Score and sort the candidates, considering both offense and defense
  std::vector<MoveScore> scored_moves;
  Player player = current_player;
  Player opponent = get_opponent(player);

  for (const auto &p : candidates) {
    int offensive_score = heuristic_evaluate(p, player);
    int defensive_score = heuristic_evaluate(p, opponent);
    // The final score for sorting is a weighted sum of offense and defense
    int final_score = offensive_score + static_cast<int>(defensive_score * DEFENSE_WEIGHT);
    scored_moves.push_back({p, final_score});
  }

  std::sort(scored_moves.begin(), scored_moves.end(),
            [](const MoveScore &a, const MoveScore &b) {
              return a.score > b.score;
            });

  // 3. 根据 move_limit 返回排序后的点
  std::vector<Point> sorted_points;
  for (const auto &sm : scored_moves) {
    sorted_points.push_back(sm.point);
    if (move_limit > 0 && sorted_points.size() >= move_limit) {
      break;
    }
  }

  return sorted_points;
}
int GomokuGame::calculate_score_from_patterns(
    const std::map<int, int> &player_patterns,
    const std::map<int, int> &opponent_patterns) const {
  auto get_pattern_count = [&](const std::map<int, int> &patterns,
                               int score_type) {
    auto it = patterns.find(score_type);
    return it == patterns.end() ? 0 : it->second;
  };

  if (get_pattern_count(player_patterns, SCORE_FIVE) > 0)
    return SCORE_FIVE;
  if (get_pattern_count(opponent_patterns, SCORE_FIVE) > 0)
    return -SCORE_FIVE;

  int player_four_live = get_pattern_count(player_patterns, SCORE_FOUR_LIVE);
  int player_four_rush = get_pattern_count(player_patterns, SCORE_FOUR_RUSH);
  int player_three_live = get_pattern_count(player_patterns, SCORE_THREE_LIVE);

  int opponent_four_live =
      get_pattern_count(opponent_patterns, SCORE_FOUR_LIVE);
  int opponent_four_rush =
      get_pattern_count(opponent_patterns, SCORE_FOUR_RUSH);
  int opponent_three_live =
      get_pattern_count(opponent_patterns, SCORE_THREE_LIVE);

  // 己方有多种必胜棋形
  if (player_four_live > 0 || player_four_rush > 1 ||
      (player_four_rush > 0 && player_three_live > 0)) {
    return SCORE_FOUR_THREE * 2; // 给予非常高的分数
  }
  if (player_three_live > 1) {
    return SCORE_DOUBLE_THREE;
  }

  // 对方有多种必胜棋形
  if (opponent_four_live > 0 || opponent_four_rush > 1 ||
      (opponent_four_rush > 0 && opponent_three_live > 0)) {
    return -SCORE_FOUR_THREE * 2;
  }
  if (opponent_three_live > 1) {
    return -SCORE_DOUBLE_THREE;
  }

  // 如果双方都没有绝对必胜的棋，则进行累加计分
  int score = 0;
  score +=
      get_pattern_count(player_patterns, SCORE_FOUR_LIVE) * SCORE_FOUR_LIVE;
  score +=
      get_pattern_count(player_patterns, SCORE_FOUR_RUSH) * SCORE_FOUR_RUSH;
  score +=
      get_pattern_count(player_patterns, SCORE_THREE_LIVE) * SCORE_THREE_LIVE;
  score +=
      get_pattern_count(player_patterns, SCORE_THREE_SLEEP) * SCORE_THREE_SLEEP;
  score += get_pattern_count(player_patterns, SCORE_TWO_LIVE) * SCORE_TWO_LIVE;
  score +=
      get_pattern_count(player_patterns, SCORE_TWO_SLEEP) * SCORE_TWO_SLEEP;
  score += get_pattern_count(player_patterns, SCORE_ONE_LIVE) * SCORE_ONE_LIVE;

  score -=
      get_pattern_count(opponent_patterns, SCORE_FOUR_LIVE) * SCORE_FOUR_LIVE;
  score -=
      get_pattern_count(opponent_patterns, SCORE_FOUR_RUSH) * SCORE_FOUR_RUSH;
  score -=
      get_pattern_count(opponent_patterns, SCORE_THREE_LIVE) * SCORE_THREE_LIVE;
  score -= get_pattern_count(opponent_patterns, SCORE_THREE_SLEEP) *
           SCORE_THREE_SLEEP;
  score -=
      get_pattern_count(opponent_patterns, SCORE_TWO_LIVE) * SCORE_TWO_LIVE;
  score -=
      get_pattern_count(opponent_patterns, SCORE_TWO_SLEEP) * SCORE_TWO_SLEEP;
  score -=
      get_pattern_count(opponent_patterns, SCORE_ONE_LIVE) * SCORE_ONE_LIVE;

  return score;
}

// --- VCT/VCF Search Implementation ---

void GomokuGame::get_line_in_direction(int r, int c, int dr, int dc,
                                       std::vector<Player> &line) const {
  line.clear();
  if (dr == 1 && dc == 0) { // Vertical
    for (int i = 0; i < BOARD_SIZE; ++i)
      line.push_back(board[i][c]);
  } else if (dr == 0 && dc == 1) { // Horizontal
    for (int i = 0; i < BOARD_SIZE; ++i)
      line.push_back(board[r][i]);
  } else if (dr == 1 && dc == 1) { // Main Diagonal (\)
    int k = std::min(r, c);
    int r_start = r - k, c_start = c - k;
    for (int i = 0; r_start + i < BOARD_SIZE && c_start + i < BOARD_SIZE; ++i) {
      line.push_back(board[r_start + i][c_start + i]);
    }
  } else { // Anti-Diagonal (/)
    int k = std::min(r, BOARD_SIZE - 1 - c);
    int r_start = r - k, c_start = c + k;
    for (int i = 0; r_start + i < BOARD_SIZE && c_start - i >= 0; ++i) {
      line.push_back(board[r_start + i][c_start - i]);
    }
  }
}

std::vector<Point> GomokuGame::find_threats(Player player, bool vcf_only) {
    std::vector<Point> threats;
    auto candidates = generate_moves();

    for (const auto &p : candidates) {
        int score = heuristic_evaluate(p, player);
        bool is_threat = false;

        if (vcf_only) {
            // For VCF, only rush-fours that create an immediate win threat
            if (score >= SCORE_FOUR_RUSH && score < SCORE_FOUR_LIVE) {
                 is_threat = true;
            }
        } else {
            // For VCT, live-threes and any-fours are considered threats.
            if (score >= SCORE_THREE_LIVE) {
                is_threat = true;
            }
        }

        if (is_threat) {
            threats.push_back(p);
        }
    }
    return threats;
}

std::vector<Point> GomokuGame::get_defenses(const Point &threat_point, Player player) {
    std::vector<Point> defenses;
    std::vector<std::vector<bool>> is_defense(BOARD_SIZE, std::vector<bool>(BOARD_SIZE, false));

    // The threat point itself is always the primary defense.
    defenses.push_back(threat_point);
    is_defense[threat_point.row][threat_point.col] = true;

    // A simple and effective defense strategy is to return all empty points
    // immediately adjacent to the threat point. This is a heuristic that covers
    // most direct threats without complex pattern matching.
    int dr[] = {-1, -1, -1, 0, 0, 1, 1, 1};
    int dc[] = {-1, 0, 1, -1, 1, -1, 0, 1};

    for (int i = 0; i < 8; ++i) {
        int r = threat_point.row + dr[i];
        int c = threat_point.col + dc[i];

        if (r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE &&
            board[r][c] == Player::NONE && !is_defense[r][c]) {
            defenses.push_back({r, c});
            is_defense[r][c] = true;
        }
    }
    
    return defenses;
}

bool GomokuGame::find_vct_move(Move &vct_move) {
  Player player = current_player;
  auto moves = generate_moves();

  for (const auto &move_point : moves) {
    board[move_point.row][move_point.col] = player;
    current_hash ^=
        zobrist_table[move_point.row][move_point.col][static_cast<int>(player)];

    if (check_win(move_point.row, move_point.col)) {
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(player)];
      board[move_point.row][move_point.col] = Player::NONE;
      vct_move = {move_point, player};
      std::cout << "VCT Found: Immediate win at (" << move_point.row << ","
                << move_point.col << ")" << std::endl;
      return true;
    }

    if (solve_vct(player, VCT_MAX_DEPTH) == VCTResult::WIN) {
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(player)];
      board[move_point.row][move_point.col] = Player::NONE;
      vct_move = {move_point, player};
      std::cout << "VCT Win Path Found starting with move at ("
                << move_point.row << "," << move_point.col << ")" << std::endl;
      return true;
    }

    current_hash ^=
        zobrist_table[move_point.row][move_point.col][static_cast<int>(player)];
    board[move_point.row][move_point.col] = Player::NONE;
  }

  return false;
}

GomokuGame::VCTResult GomokuGame::solve_vct(Player player, int depth) {
  if (depth <= 0) {
    return VCTResult::UNKNOWN;
  }

  // --- Transposition Table Lookup ---
  auto it = vct_transposition_table.find(current_hash);
  if (it != vct_transposition_table.end()) {
    return it->second;
  }

  Player opponent = get_opponent(player);
  auto threats = find_threats(player);

  if (threats.empty()) {
    vct_transposition_table[current_hash] = VCTResult::LOSS;
    return VCTResult::LOSS;
  }

  // OR Node: Try to find any threat that leads to a win
  for (const auto &threat_point : threats) {
    board[threat_point.row][threat_point.col] = player;
    current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                 [static_cast<int>(player)];

    // Check for immediate win after making the threat
    if (check_win(threat_point.row, threat_point.col)) {
      current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                   [static_cast<int>(player)];
      board[threat_point.row][threat_point.col] = Player::NONE;
      vct_transposition_table[current_hash] = VCTResult::WIN;
      return VCTResult::WIN;
    }

    auto defenses = get_defenses(threat_point, opponent);
    bool all_defenses_countered = true;

    // AND Node: All opponent defenses must be countered
    for (const auto &defense_point : defenses) {
      board[defense_point.row][defense_point.col] = opponent;
      current_hash ^= zobrist_table[defense_point.row][defense_point.col]
                                   [static_cast<int>(opponent)];

      if (solve_vct(player, depth - 1) != VCTResult::WIN) {
        all_defenses_countered = false;
      }

      current_hash ^= zobrist_table[defense_point.row][defense_point.col]
                                   [static_cast<int>(opponent)];
      board[defense_point.row][defense_point.col] =
          Player::NONE; // Backtrack defense

      if (!all_defenses_countered) {
        break; // Pruning
      }
    }

    current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                 [static_cast<int>(player)];
    board[threat_point.row][threat_point.col] =
        Player::NONE; // Backtrack threat

    if (all_defenses_countered) {
      vct_transposition_table[current_hash] = VCTResult::WIN;
      return VCTResult::WIN; // Found a winning VCT sequence
    }
  }

  vct_transposition_table[current_hash] = VCTResult::LOSS;
  return VCTResult::LOSS; // No winning VCT sequence found
}

bool GomokuGame::find_vcf_move(Move &vcf_move) {
  Player player = current_player;
  auto moves = generate_moves();

  for (const auto &move_point : moves) {
    board[move_point.row][move_point.col] = player;
    current_hash ^=
        zobrist_table[move_point.row][move_point.col][static_cast<int>(player)];

    if (check_win(move_point.row, move_point.col)) {
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(player)];
      board[move_point.row][move_point.col] = Player::NONE;
      vcf_move = {move_point, player};
      std::cout << "VCF Found: Immediate win at (" << move_point.row << ","
                << move_point.col << ")" << std::endl;
      return true;
    }

    if (solve_vcf(player, VCT_MAX_DEPTH) == VCTResult::WIN) {
      current_hash ^= zobrist_table[move_point.row][move_point.col]
                                   [static_cast<int>(player)];
      board[move_point.row][move_point.col] = Player::NONE;
      vcf_move = {move_point, player};
      std::cout << "VCF Win Path Found starting with move at ("
                << move_point.row << "," << move_point.col << ")" << std::endl;
      return true;
    }

    current_hash ^=
        zobrist_table[move_point.row][move_point.col][static_cast<int>(player)];
    board[move_point.row][move_point.col] = Player::NONE;
  }
  return false;
}

GomokuGame::VCTResult GomokuGame::solve_vcf(Player player, int depth) {
  if (depth <= 0)
    return VCTResult::UNKNOWN;

  auto it = vct_transposition_table.find(current_hash);
  if (it != vct_transposition_table.end())
    return it->second;

  Player opponent = get_opponent(player);
  auto threats = find_threats(player, true); // VCF only considers rush-fours

  if (threats.empty()) {
    vct_transposition_table[current_hash] = VCTResult::LOSS;
    return VCTResult::LOSS;
  }

  for (const auto &threat_point : threats) {
    board[threat_point.row][threat_point.col] = player;
    current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                 [static_cast<int>(player)];

    if (check_win(threat_point.row, threat_point.col)) {
      current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                   [static_cast<int>(player)];
      board[threat_point.row][threat_point.col] = Player::NONE;
      vct_transposition_table[current_hash] = VCTResult::WIN;
      return VCTResult::WIN;
    }

    auto defenses = get_defenses(threat_point, opponent);
    bool all_defenses_countered = true;

    for (const auto &defense_point : defenses) {
      board[defense_point.row][defense_point.col] = opponent;
      current_hash ^= zobrist_table[defense_point.row][defense_point.col]
                                   [static_cast<int>(opponent)];

      if (solve_vcf(player, depth - 1) != VCTResult::WIN) {
        all_defenses_countered = false;
      }

      current_hash ^= zobrist_table[defense_point.row][defense_point.col]
                                   [static_cast<int>(opponent)];
      board[defense_point.row][defense_point.col] = Player::NONE;

      if (!all_defenses_countered)
        break;
    }

    current_hash ^= zobrist_table[threat_point.row][threat_point.col]
                                 [static_cast<int>(player)];
    board[threat_point.row][threat_point.col] = Player::NONE;

    if (all_defenses_countered) {
      vct_transposition_table[current_hash] = VCTResult::WIN;
      return VCTResult::WIN;
    }
  }

  vct_transposition_table[current_hash] = VCTResult::LOSS;
  return VCTResult::LOSS;
}
