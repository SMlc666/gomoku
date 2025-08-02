from flask import Flask, request, jsonify, render_template
import os
import sys

# 将脚本所在目录添加到sys.path，以便能找到gomoku_core模块
sys.path.append(os.path.dirname(os.path.abspath(__file__)))

try:
    import gomoku_core
except ImportError:
    print("错误：无法导入 'gomoku_core' 模块。")
    print("请确保已经使用 'xmake' 命令成功编译了C++核心。")
    sys.exit(1)

# 初始化Flask应用
app = Flask(__name__, static_folder='static', template_folder='templates')

# 创建一个全局的游戏实例
game = gomoku_core.GomokuGame()

@app.route('/')
def index():
    """渲染并返回主游戏界面 index.html。"""
    return render_template('index.html')

@app.route('/api/game/start', methods=['POST'])
def start_game():
    """开始新游戏 API"""
    data = request.json
    mode = data.get('mode', 'pvp')
    player_color = data.get('player_color', 'black')
    
    game.start_game(mode, player_color)
    
    # 如果是PVE模式且玩家选择白色，则AI（黑色）需要先走一步
    if mode == 'pve' and player_color == 'white':
        game.trigger_ai_move()
  
    return jsonify({
        "status": "ok",
        "message": "新游戏开始。",
        "board": game.get_board(),
        "current_turn": game.get_current_turn(),
        "move_history": [
            {"point": {"row": m.point.row, "col": m.point.col}, "player": m.player}
            for m in game.get_move_history()
        ]
    })

@app.route('/api/game/move', methods=['POST'])
def make_move():
    """玩家落子 API"""
    data = request.json
    row, col = data['row'], data['col']

    if not game.make_move(row, col):
        return jsonify({"status": "error", "message": "无效落子"}), 400

    last_move_obj = game.get_last_move()
    move_history_raw = game.get_move_history()
    response = {
        "status": "ok",
        "board": game.get_board(),
        "current_turn": game.get_current_turn(),
        "last_move": {
            "point": {"row": last_move_obj.point.row, "col": last_move_obj.point.col},
            "player": last_move_obj.player
        },
        "move_history": [
            {"point": {"row": m.point.row, "col": m.point.col}, "player": m.player}
            for m in move_history_raw
        ]
    }

    if game.is_game_over():
        response["status"] = "game_over"
        response["winner"] = game.get_winner()
        winning_line_raw = game.get_winning_line()
        response["winning_line"] = [
            {"row": p.row, "col": p.col} for p in winning_line_raw
        ]

    return jsonify(response)

@app.route('/api/game/state', methods=['GET'])
def get_state():
    """获取当前游戏状态 API"""
    last_move_obj = game.get_last_move()
    move_history_raw = game.get_move_history()
    response = {
        "status": "ok",
        "board": game.get_board(),
        "current_turn": game.get_current_turn(),
        "last_move": {
            "point": {"row": last_move_obj.point.row, "col": last_move_obj.point.col},
            "player": last_move_obj.player
        },
        "move_history": [
            {"point": {"row": m.point.row, "col": m.point.col}, "player": m.player}
            for m in move_history_raw
        ]
    }
    if game.is_game_over():
        response["status"] = "game_over"
        response["winner"] = game.get_winner()
        winning_line_raw = game.get_winning_line()
        response["winning_line"] = [
            {"row": p.row, "col": p.col} for p in winning_line_raw
        ]
    return jsonify(response)

@app.route('/api/game/undo', methods=['POST'])
def undo_move():
    """悔棋 API"""
    if not game.undo_move():
        return jsonify({"status": "error", "message": "无法悔棋"}), 400
        
    last_move_obj = game.get_last_move()
    move_history_raw = game.get_move_history()
    return jsonify({
        "status": "ok",
        "board": game.get_board(),
        "current_turn": game.get_current_turn(),
        "last_move": {
            "point": {"row": last_move_obj.point.row, "col": last_move_obj.point.col},
            "player": last_move_obj.player
        },
        "move_history": [
            {"point": {"row": m.point.row, "col": m.point.col}, "player": m.player}
            for m in move_history_raw
        ]
    })

@app.route('/api/game/ai-debug', methods=['GET'])
def get_ai_debug_info():
    """获取AI调试信息 API"""
    debug_info = game.get_ai_debug_info()
    
    # 将C++对象列表转换为字典列表
    response_data = [
        {
            "point": {"row": info.point.row, "col": info.point.col},
            "score": info.score
        }
        for info in debug_info
    ]
    
    return jsonify(response_data)

@app.route('/api/game/eval-history', methods=['GET'])
def get_eval_history():
    """获取历史评估分数 API"""
    history = game.get_evaluation_history()
    response_data = [
        {"black": entry.black_score, "white": entry.white_score}
        for entry in history
    ]
    return jsonify(response_data)

if __name__ == '__main__':
    app.run(debug=True, host='0.0.0.0', port=5000)