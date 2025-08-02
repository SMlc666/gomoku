document.addEventListener('DOMContentLoaded', () => {
    // --- DOM Elements ---
    const canvas = document.getElementById('gomoku-board');
    const ctx = canvas.getContext('2d');
    const messageArea = document.getElementById('message-area');
    const startGameBtn = document.getElementById('start-game');
    const undoMoveBtn = document.getElementById('undo-move');
    const gameModeSelect = document.getElementById('game-mode');
    const playerColorSelect = document.getElementById('player-color');
    const playerColorGroup = document.getElementById('player-color-group');
    const showOrderCheckbox = document.getElementById('show-order');
    const highlightLastCheckbox = document.getElementById('highlight-last');
    const showAIDebugCheckbox = document.getElementById('show-ai-debug');
    const chartCanvas = document.getElementById('evaluation-chart');

    let evalChart = null;

    // --- Board Constants ---
    const BOARD_SIZE = 15;
    const PADDING = 40;
    const CELL_SIZE = (canvas.width - 2 * PADDING) / (BOARD_SIZE - 1);
    const PIECE_RADIUS = CELL_SIZE / 2 * 0.9;

    let moveHistory = [];

    // --- Drawing Functions ---

    function drawBoard() {
        ctx.clearRect(0, 0, canvas.width, canvas.height);
        ctx.strokeStyle = '#6d4c41';
        ctx.lineWidth = 1;

        // Draw grid lines
        for (let i = 0; i < BOARD_SIZE; i++) {
            // Vertical lines
            ctx.beginPath();
            ctx.moveTo(PADDING + i * CELL_SIZE, PADDING);
            ctx.lineTo(PADDING + i * CELL_SIZE, canvas.height - PADDING);
            ctx.stroke();
            // Horizontal lines
            ctx.beginPath();
            ctx.moveTo(PADDING, PADDING + i * CELL_SIZE);
            ctx.lineTo(canvas.width - PADDING, PADDING + i * CELL_SIZE);
            ctx.stroke();
        }

        // Draw coordinates
        ctx.fillStyle = '#333';
        ctx.font = '16px Arial';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        for (let i = 0; i < BOARD_SIZE; i++) {
            // Alphabetical (A-O)
            ctx.fillText(String.fromCharCode('A'.charCodeAt(0) + i), PADDING + i * CELL_SIZE, PADDING / 2);
            // Numerical (1-15)
            ctx.fillText(i + 1, PADDING / 2, PADDING + i * CELL_SIZE);
        }

        // Draw star points
        const starPoints = [
            { r: 3, c: 3 }, { r: 3, c: 11 },
            { r: 11, c: 3 }, { r: 11, c: 11 },
            { r: 7, c: 7 } // Center (Tengen)
        ];
        ctx.fillStyle = '#6d4c41';
        starPoints.forEach(p => {
            ctx.beginPath();
            ctx.arc(PADDING + p.c * CELL_SIZE, PADDING + p.r * CELL_SIZE, 5, 0, 2 * Math.PI);
            ctx.fill();
        });
    }

    function drawPieces(board, lastMove, moveHistory) {
        // Draw all pieces first
        for (let r = 0; r < BOARD_SIZE; r++) {
            for (let c = 0; c < BOARD_SIZE; c++) {
                if (board[r][c] !== 0) {
                    drawPiece(r, c, board[r][c]);
                }
            }
        }

        // Draw move order numbers on top of pieces
        if (showOrderCheckbox.checked && moveHistory) {
            ctx.font = '12px Arial';
            ctx.textAlign = 'center';
            ctx.textBaseline = 'middle';
            moveHistory.forEach((move, index) => {
                const player = move.player === 'black' ? 1 : 2;
                ctx.fillStyle = player === 1 ? 'white' : 'black';
                ctx.fillText(index + 1, PADDING + move.point.col * CELL_SIZE, PADDING + move.point.row * CELL_SIZE);
            });
        }
        
        // Highlight last move
        if (highlightLastCheckbox.checked && lastMove && lastMove.point.row !== -1) {
            ctx.strokeStyle = 'red';
            ctx.lineWidth = 2;
            ctx.strokeRect(
                PADDING + lastMove.point.col * CELL_SIZE - PIECE_RADIUS,
                PADDING + lastMove.point.row * CELL_SIZE - PIECE_RADIUS,
                PIECE_RADIUS * 2,
                PIECE_RADIUS * 2
            );
        }
    }

    function drawPiece(row, col, player) {
        ctx.beginPath();
        ctx.arc(PADDING + col * CELL_SIZE, PADDING + row * CELL_SIZE, PIECE_RADIUS, 0, 2 * Math.PI);
        if (player === 1) { // Black
            ctx.fillStyle = 'black';
        } else { // White
            ctx.fillStyle = 'white';
        }
        ctx.fill();
        ctx.strokeStyle = '#555';
        ctx.lineWidth = 1;
        ctx.stroke();
    }
    
    function drawWinningLine(winningLine) {
        if (!winningLine || winningLine.length < 2) return;
        ctx.beginPath();
        const start = winningLine[0];
        const end = winningLine[winningLine.length - 1];
        ctx.moveTo(PADDING + start.col * CELL_SIZE, PADDING + start.row * CELL_SIZE);
        ctx.lineTo(PADDING + end.col * CELL_SIZE, PADDING + end.row * CELL_SIZE);
        ctx.strokeStyle = 'rgba(255, 0, 0, 0.7)';
        ctx.lineWidth = 5;
        ctx.stroke();
    }

    async function drawAIDebugInfo(board) {
        if (!showAIDebugCheckbox.checked || !board) return;

        const debugData = await apiCall('/api/game/ai-debug', 'GET');
        if (!debugData) return;

        ctx.font = 'bold 11px Arial';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';

        debugData.forEach(info => {
            const { point, score } = info;
            // 不在有棋子的地方或分数为0时绘制
            if (score === 0 || board[point.row][point.col] !== 0) {
                return;
            }

            const x = PADDING + point.col * CELL_SIZE;
            const y = PADDING + point.row * CELL_SIZE;

            // 根据分数设定更清晰的颜色
            let textColor;
            if (score >= 10000) { // 必胜/极强
                textColor = '#FFD700'; // Gold
            } else if (score > 500) { // 强
                textColor = '#228B22'; // ForestGreen
            } else if (score > 0) { // 一般
                textColor = '#90EE90'; // LightGreen
            } else if (score < -10000) { // 必败/极弱
                textColor = '#DC143C'; // Crimson
            } else if (score < -500) { // 弱
                textColor = '#FF6347'; // Tomato
            } else { // 稍弱
                textColor = '#F08080'; // LightCoral
            }

            // 添加黑色描边以增强对比度
            ctx.strokeStyle = 'rgba(0, 0, 0, 0.8)';
            ctx.lineWidth = 2.5;
            ctx.strokeText(score, x, y);

            // 绘制分数文本
            ctx.fillStyle = textColor;
            ctx.fillText(score, x, y);
        });
    }

    function updateEvaluationChart(history) {
        if (!history) return;

        // Clear chart if history is empty
        if (evalChart && history.length === 0) {
            evalChart.data.labels = [];
            evalChart.data.datasets.forEach((dataset) => {
                dataset.data = [];
            });
            evalChart.update();
            return;
        }
        if (history.length === 0) return;

        const labels = Array.from({ length: history.length }, (_, i) => `T${i + 1}`);
        const blackData = history.map(e => e.black);
        const whiteData = history.map(e => e.white);

        const allScores = [...blackData, ...whiteData];
        const dataMin = Math.min(...allScores);
        const dataMax = Math.max(...allScores);

        const range = dataMax - dataMin;
        const padding = range === 0 ? 100 : range * 0.1;

        let yMin = Math.floor((dataMin - padding) / 100) * 100;
        let yMax = Math.ceil((dataMax + padding) / 100) * 100;

        if (dataMin >= 0) {
            yMin = 0;
        }
        if (dataMax <= 0) {
            yMax = 0;
        }
        if (yMin >= yMax) {
            yMax = yMin + 200;
        }


        if (evalChart) {
            evalChart.data.labels = labels;
            evalChart.data.datasets[0].data = blackData;
            evalChart.data.datasets[1].data = whiteData;
            evalChart.options.scales.y.min = yMin;
            evalChart.options.scales.y.max = yMax;
            evalChart.update();
        } else {
            const ctx = chartCanvas.getContext('2d');
            evalChart = new Chart(ctx, {
                type: 'line',
                data: {
                    labels: labels,
                    datasets: [
                        {
                            label: '黑棋评估',
                            data: blackData,
                            borderColor: 'rgba(0, 0, 0, 0.8)',
                            backgroundColor: 'rgba(0, 0, 0, 0.1)',
                            tension: 0.1
                        },
                        {
                            label: '白棋评估',
                            data: whiteData,
                            borderColor: 'rgba(200, 200, 200, 0.8)',
                            backgroundColor: 'rgba(255, 255, 255, 0.3)',
                            tension: 0.1
                        }
                    ]
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    scales: {
                        y: {
                            min: yMin,
                            max: yMax,
                        }
                    }
                }
            });
        }
    }

    // --- API Communication ---

    async function apiCall(endpoint, method = 'POST', body = null) {
        try {
            const options = {
                method,
                headers: { 'Content-Type': 'application/json' },
            };
            if (body) {
                options.body = JSON.stringify(body);
            }
            const response = await fetch(endpoint, options);
            if (!response.ok) {
                const errorData = await response.json();
                throw new Error(errorData.message || '服务器错误');
            }
            return await response.json();
        } catch (error) {
            updateMessage(error.message, true);
            return null;
        }
    }

    async function startGame() {
        const mode = gameModeSelect.value;
        const playerColor = playerColorSelect.value;
        const data = await apiCall('/api/game/start', 'POST', { mode, player_color: playerColor });
        if (data) {
            updateUI(data);
            updateMessage(`新游戏开始，轮到 ${data.current_turn === 'black' ? '黑棋' : '白棋'}`);
            const history = await apiCall('/api/game/eval-history', 'GET');
            updateEvaluationChart(history);
        }
    }

    async function makeMove(row, col) {
        const data = await apiCall('/api/game/move', 'POST', { row, col });
        if (data) {
            updateUI(data);
            const history = await apiCall('/api/game/eval-history', 'GET');
            updateEvaluationChart(history);
        }
    }
    
    async function undoMove() {
        const data = await apiCall('/api/game/undo', 'POST', {});
        if (data) {
            updateUI(data);
            updateMessage(`悔棋成功，轮到 ${data.current_turn === 'black' ? '黑棋' : '白棋'}`);
            const history = await apiCall('/api/game/eval-history', 'GET');
            updateEvaluationChart(history);
        }
    }

    async function redrawBoard() {
        const data = await apiCall('/api/game/state', 'GET');
        if (data) {
            updateUI(data);
        }
    }

    // --- UI Update ---

    function updateUI(data) {
        drawBoard();
        drawAIDebugInfo(data.board);
        
        drawPieces(data.board, data.last_move, data.move_history);

        if (data.status === 'game_over') {
            drawWinningLine(data.winning_line);
            const winner = data.winner === 'black' ? '黑棋' : '白棋';
            updateMessage(`游戏结束！${winner} 获胜！`, false);
        } else {
            const turn = data.current_turn === 'black' ? '黑棋' : '白棋';
            updateMessage(`轮到 ${turn} 落子`);
        }
    }
    
    function updateMessage(msg, isError = false) {
        messageArea.textContent = msg;
        messageArea.style.color = isError ? '#d32f2f' : '#333';
    }

    // --- Event Listeners ---

    canvas.addEventListener('click', (event) => {
        const rect = canvas.getBoundingClientRect();
        const x = event.clientX - rect.left;
        const y = event.clientY - rect.top;

        const col = Math.round((x - PADDING) / CELL_SIZE);
        const row = Math.round((y - PADDING) / CELL_SIZE);

        if (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE) {
            makeMove(row, col);
        }
    });

    gameModeSelect.addEventListener('change', () => {
        playerColorGroup.style.display = gameModeSelect.value === 'pve' ? 'block' : 'none';
    });

    startGameBtn.addEventListener('click', startGame);
    undoMoveBtn.addEventListener('click', undoMove);
    showOrderCheckbox.addEventListener('change', redrawBoard);
    highlightLastCheckbox.addEventListener('change', redrawBoard);
    showAIDebugCheckbox.addEventListener('change', redrawBoard);

    // --- Initial Load ---
    playerColorGroup.style.display = 'none'; // Hide PVE option initially
    drawBoard();
    updateMessage('请点击 "开始新游戏"');
});