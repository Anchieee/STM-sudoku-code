"use strict";


let socket = null;
let serialConnected = false;
let demoMode = new URLSearchParams(location.search).get("demo") === "1";
let boardSize = 0, board = [], given = [];
let selectedRow = 0, selectedColumn = 0, selectedNumber = 1;
let gameStatus = "SELECT_LEVEL", currentLux = null, mistakes = 0;
let remainingSeconds = 300;
let feedbackTimer = null;
let modalKind = "", modalStep = 0, resultVisualState = "";
let resultPhase = "MEME", choiceSide = "RIGHT", choiceArmed = false;
let memeSlideInterval = null;
const MEME_CYCLE_MS = 3000;

let activeScreen = "MENU";


let demoConnectionPreview = demoMode && new URLSearchParams(location.search).get("screen") === "connect";
let firmwareScreenSeen = false;
let connectionIntroFinished = false;
let connectionIntroTimer = null;

const $ = id => document.getElementById(id);
const sizes = [4, 6, 9];

function connectWebSocket() {
    const protocol = location.protocol === "https:" ? "wss" : "ws";
    socket = new WebSocket(`${protocol}://${location.host}`);
    socket.addEventListener("open", () => sendCommand("CMD:SYNC", true));
    socket.addEventListener("message", event => handleMessage(String(event.data).trim()));
    socket.addEventListener("close", () => {
        serialConnected = false; updateConnectionText();
        
        
    });
    socket.addEventListener("error", error => console.warn("WebSocket:", error));
}


window.addEventListener("focus", () => {
    if (demoMode) return;
    if (!socket || socket.readyState === WebSocket.CLOSED) connectWebSocket();
    else if (socket.readyState === WebSocket.OPEN && !serialConnected) {
        socket.send("SERVER:RECONNECT");
    }
});

function sendCommand(command, allowWithoutSerial = false) {
    
    if (demoMode) return demoHandleCommand(command);
    if (command !== "CMD:SYNC") {
        console.warn("[DISPLAY ONLY] Ignored browser gameplay command:", command);
        return false;
    }
    if (!socket || socket.readyState !== WebSocket.OPEN) {
        setMessage("WEB SERVER DISCONNECTED", "error"); return false;
    }
    if (!serialConnected && !allowWithoutSerial) {
        setMessage("STM32 NOT CONNECTED", "error"); return false;
    }
    socket.send(command);
    return true;
}

function handleMessage(message) {
    if (!message) return;
    if (message === "SERIAL:CONNECTED") {
        serialConnected = true; updateConnectionText();
        scheduleConnectionIntro();
        sendCommand("CMD:SYNC", true); return;
    }
    if (message === "SERIAL:DISCONNECTED" || message === "SERIAL:ERROR") {
        serialConnected = false; updateConnectionText(); return;
    }
    if (message === "SERVER:CONNECTED") return;
    if (!message.startsWith("WEB:")) return;
    const pieces = message.split(":");
    const kind = pieces[1];
    const payload = pieces.slice(2);
    if (kind === "READY") {
        serialConnected = true; updateConnectionText();
        scheduleConnectionIntro();
    } else if (kind === "SCREEN") {
        showScreen(payload[0]);
    } else if (kind === "LEVEL") {
        const n = Number(payload[0]);
        if (!sizes.includes(n)) return;
        boardSize = n;
        $("boardRegion").dataset.size = String(n);
        $("levelText").textContent = `${n}×${n}`;
        drawLabels(); updatePotentiometer(); updateSelectionPanel();
    } else if (kind === "BOARD" || kind === "GIVEN") {
        const n = Number(payload[0]);
        const digits = payload[1] || "";
        if (!sizes.includes(n) || digits.length !== n * n || !/^[0-9]+$/.test(digits)) return;
        boardSize = n;
        $("boardRegion").dataset.size = String(n);
        const array = Array.from({ length: n }, (_, row) =>
            Array.from({ length: n }, (_, col) => Number(digits[row * n + col])));
        if (kind === "BOARD") board = array;
        else given = array;
        drawLabels(); drawBoard(); updateRemaining();
    } else if (kind === "CURSOR") {
        selectedRow = Math.max(0, Math.min(boardSize - 1, Number(payload[0]) || 0));
        selectedColumn = Math.max(0, Math.min(boardSize - 1, Number(payload[1]) || 0));
        updateSelectionPanel(); drawBoard();
    } else if (kind === "NUMBER") {
        selectedNumber = Number(payload[0]) || 1;
        updateSelectionPanel(); updatePotentiometer();
    } else if (kind === "TIME") {
        updateTime(Number(payload[0]));
    } else if (kind === "MISTAKES") {
        mistakes = Math.min(3, Math.max(0, Number(payload[0]) || 0));
        updateMistakes();
        if (gameStatus === "MISTAKE" && modalKind === "mistake" && modalStep !== Math.min(2, Math.max(1, mistakes)))
            openMeme("mistake", Math.min(2, Math.max(1, mistakes)));
    } else if (kind === "LUX") {
        handleLux(payload[0]);
    } else if (kind === "STATUS") {
        const next = payload[0] || "SELECT_LEVEL";
        if (gameStatus !== next) resultVisualState = "";
        if (!["WIN", "LOST"].includes(next)) {
            resultPhase = "MEME";
            choiceSide = "RIGHT";
            choiceArmed = false;
        }
        gameStatus = next;
        updateStatus();
    } else if (kind === "RESULT_PHASE") {
        resultPhase = payload[0] || "MEME";
        if (["WIN", "LOST"].includes(gameStatus)) updateStatus();
    } else if (kind === "CHOICE") {
        choiceSide = payload[0] === "LEFT" ? "LEFT" : "RIGHT";
        choiceArmed = payload[1] === "1";
        updateChoiceHighlight();
    } else if (kind === "LOSS_REASON") {
        const el = $("lossReasonText");
        if (el) el.textContent = payload[0] === "TIMEOUT" ? "TIME RAN OUT" : "3 MISTAKES";
    } else if (kind === "FEEDBACK") {
        showFeedback(payload[0]);
    }
}


function scheduleConnectionIntro() {
    if (demoMode || connectionIntroFinished || connectionIntroTimer !== null) return;
    connectionIntroTimer = window.setTimeout(() => {
        connectionIntroTimer = null;
        connectionIntroFinished = true;
        renderAppScreen();
    }, 1650);
}
function renderAppScreen() {
    const connecting = demoConnectionPreview ||
        (!demoMode && (!serialConnected || !firmwareScreenSeen || !connectionIntroFinished));
    $("connectionScreen").classList.toggle("active", connecting);
    $("startScreen").classList.toggle("active", !connecting && activeScreen !== "GAME");
    $("gameScreen").classList.toggle("active", !connecting && activeScreen === "GAME");
    $("sleepOverlay").classList.toggle("active", activeScreen === "SLEEP" && !connecting);
}
function showScreen(screen) {
    activeScreen = screen;
    firmwareScreenSeen = true;
    renderAppScreen();
    if (screen === "MENU") {
        hideMeme(); hideChoices(); hideCompletion();
        if ($("lossReasonText")) $("lossReasonText").textContent = "";
        resultVisualState = "";
    }
}
function updateConnectionState() {
    const box = $("connectionState"), label = $("connectionStateText"), sub = $("connectionSubtext");
    if (!box || !label || !sub) return;
    const online = demoMode || serialConnected;
    box.classList.toggle("connected", online);
    box.classList.toggle("disconnected", !online);
    label.textContent = online ? "CONNECTED" : "WAITING FOR STM32";
    sub.textContent = demoMode ?
        "UI preview mode — no STM32 board required. Hardware behavior is simulated." : online ?
        "STM32 SERIAL CONNECTED · LOADING CURRENT GAME STATE..." :
        "Connect your NUCLEO-F411RE via USB and start node server.js on this computer.";
    $("previewDemoLink").hidden = !demoMode && online;
    $("previewDemoLink").innerHTML = demoConnectionPreview ?
        "OPEN LEVEL SELECT (DEMO) <span>→</span>" :
        "PREVIEW UI WITHOUT STM32 <span>→</span>";
}
function wakeScreen() {
    if (activeScreen === "SLEEP" || gameStatus === "MENU_SLEEP")
        sendCommand("CMD:WAKE");
}
function updateConnectionText() {
    const element = $("connectionText");
    if (!element) return;
    element.textContent = demoMode ? "DEMO MODE — STM32 NOT REQUIRED" :
        serialConnected ? "STM32 CONNECTED — SELECT LEVEL" :
            "WAITING FOR STM32 SERIAL CONNECTION";
    element.className = `start-hint ${serialConnected || demoMode ? "connected" : "disconnected"}`;
    updateConnectionState();
    renderAppScreen();
}

function drawLabels() {
    if (!boardSize) return;
    const cols = $("columnLabels"), rows = $("rowLabels");
    cols.replaceChildren(); rows.replaceChildren();
    cols.style.gridTemplateColumns = `repeat(${boardSize}, var(--cell-size))`;
    rows.style.gridTemplateRows = `repeat(${boardSize}, var(--cell-size))`;
    for (let i = 0; i < boardSize; i++) {
        const col = document.createElement("span"); col.textContent = String.fromCharCode(65 + i);
        cols.appendChild(col);
        const row = document.createElement("span"); row.textContent = String(i + 1);
        rows.appendChild(row);
    }
}
function blockDimensions(n) {
    return n === 4 ? [2, 2] : n === 6 ? [2, 3] : [3, 3];
}
function drawBoard() {
    const element = $("sudokuBoard");
    if (!boardSize || board.length !== boardSize) { element.replaceChildren(); return; }
    element.replaceChildren();
    element.style.gridTemplateColumns = `repeat(${boardSize}, var(--cell-size))`;
    element.style.gridTemplateRows = `repeat(${boardSize}, var(--cell-size))`;
    const [br, bc] = blockDimensions(boardSize);
    for (let r = 0; r < boardSize; r++) {
        for (let c = 0; c < boardSize; c++) {
            const el = document.createElement("div");
            el.className = "cell";
            const value = board[r]?.[c] || 0;
            if (given[r]?.[c]) el.classList.add("fixed");
            else if (value) el.classList.add("user-value");
            if (r === selectedRow || c === selectedColumn) el.classList.add("axis-highlight");
            if (r === selectedRow && c === selectedColumn) el.classList.add("cursor");
            if ((c + 1) % bc === 0 && c !== boardSize - 1) el.style.borderRight = "3px solid #049cdb";
            if ((r + 1) % br === 0 && r !== boardSize - 1) el.style.borderBottom = "3px solid #049cdb";
            el.textContent = value === 0 ? "" : String(value);
            element.appendChild(el);
        }
    }
}
function updateSelectionPanel() {
    $("selectedColumn").textContent = String.fromCharCode(65 + selectedColumn);
    $("selectedRow").textContent = String(selectedRow + 1);
    $("selectedNumber").textContent = String(selectedNumber);
}
function updatePotentiometer() {
    $("knobNumber").textContent = String(selectedNumber);
    $("sevenSegNumber").textContent = String(selectedNumber);
    const fraction = boardSize > 1 ? (selectedNumber - 1) / (boardSize - 1) : 0;
    $("knobIndicator").style.transform = `rotate(${-135 + Math.max(0, Math.min(1, fraction)) * 270}deg)`;
}
function updateRemaining() {
    if (board.length !== boardSize || !boardSize) { $("remainingText").textContent = "0 / 0"; return; }
    let editable = 0, empty = 0;
    for (let r = 0; r < boardSize; r++) for (let c = 0; c < boardSize; c++) {
        if (!given[r]?.[c]) { editable++; if (!board[r][c]) empty++; }
    }
    $("remainingText").textContent = `${empty} / ${editable}`;
}
function updateMistakes() {
    const target = $("mistakeText");
    if (target) target.textContent = `${mistakes} / 3`;
}
function updateTime(seconds) {
    if (!Number.isFinite(seconds)) return;
    remainingSeconds = Math.max(0, Math.floor(seconds));
    const min = Math.floor(remainingSeconds / 60), sec = remainingSeconds % 60;
    $("timeText").textContent = `${min}:${String(sec).padStart(2, "0")}`;
    updateTimeLEDs(remainingSeconds);
}
function updateTimeLEDs(seconds) {
    
    const onCount = Math.min(4, Math.ceil(Math.max(0, seconds) / 75));
    for (let i = 1; i <= 4; i++) $("timeLed" + i)?.classList.toggle("active", i <= onCount);
}
function handleLux(value) {
    const el = $("luxText");
    if (value === "WAITING") {
        currentLux = null; if (el) el.textContent = "WAITING"; return;
    }
    const lux = Number(value);
    if (!Number.isFinite(lux) || lux < 0) return;
    currentLux = lux;
    if (el) el.textContent = `${lux.toFixed(1)} lux`;
}

function updateStatus() {
    const statusElement = $("statusText");
    statusElement.textContent = gameStatus;
    statusElement.classList.toggle("state-win", gameStatus === "WIN");
    statusElement.classList.toggle("state-lost", gameStatus === "LOST");
    statusElement.classList.toggle("state-mistake", gameStatus === "MISTAKE");
    const overlay = $("pauseOverlay");
    const paused = ["PAUSED", "PAUSED_IDLE", "PAUSED_DARK"].includes(gameStatus);
    overlay.classList.toggle("active", paused);
    if (paused) {
        const detail = gameStatus === "PAUSED_DARK" ?
            ["TOO DARK", "MOVE TO A BRIGHT AREA"] :
            gameStatus === "PAUSED_IDLE" ?
                ["AUTO PAUSED", "IDLE FOR 75 SECONDS"] :
                ["GAME PAUSED", "PRESS RESUME TO CONTINUE"];
        $("pauseTitle").textContent = detail[0];
        $("pauseDescription").textContent = detail[1];
        $("resumeButton").disabled = gameStatus === "PAUSED_DARK";
        setMessage(detail[0], "warning");
    } else if (gameStatus === "PLAYING") {
        
        hideChoices(); hideCompletion();
        if (modalKind) hideMeme();
        setMessage("SELECT COLUMN, ROW AND NUMBER", "");
    } else if (gameStatus === "MISTAKE") {
        if (resultVisualState !== "MISTAKE") {
            resultVisualState = "MISTAKE";
            openMeme("mistake", Math.min(2, Math.max(1, mistakes)));
        }
    } else if (gameStatus === "LOST" || gameStatus === "WIN") {
        const visual = `${gameStatus}:${resultPhase}`;
        if (resultVisualState !== visual) {
            resultVisualState = visual;
            if (resultPhase === "MEME") {
                hideChoices(); hideCompletion();
                openMeme(gameStatus === "LOST" ? "lost" : "win", 1, true);
            } else if (resultPhase === "CHOICE") {
                hideMeme(); hideCompletion();
                openResultChoices();
            } else if (resultPhase === "COMPLETE") {
                hideMeme(); hideChoices(); showCompletion();
            }
        }
        if (resultPhase === "CHOICE") updateChoiceHighlight();
    }
    if (gameStatus === "MENU_SLEEP") showScreen("SLEEP");
    else if (gameStatus === "SELECT_LEVEL") showScreen("MENU");
}
function showFeedback(type) {
    const messages = {
        CORRECT: ["CORRECT!", "success"], WRONG: ["INVALID NUMBER — MISTAKE", "error"],
        FIXED: ["THIS CELL IS FIXED — NO MISTAKE", "warning"],
        ALREADY: ["THIS NUMBER IS ALREADY ENTERED", "warning"],
        TOO_DARK: ["LIGHT TOO LOW TO RESUME", "warning"],
        WIN: ["SUDOKU COMPLETE!", "success"], LOST: ["GAME OVER", "error"]
    };
    if (!messages[type]) return;
    setMessage(...messages[type]);
    if (feedbackTimer) clearTimeout(feedbackTimer);
    feedbackTimer = setTimeout(() => {
        if (gameStatus === "PLAYING") setMessage("SELECT COLUMN, ROW AND NUMBER", "");
    }, 1200);
}
function setMessage(text, kind = "") {
    const el = $("messageBox");
    if (!el) return;
    el.textContent = text; el.className = "message-box";
    if (kind) el.classList.add(kind);
}


function updateMemeImage() {
    if (!modalKind) return;
    $("memeImage").src = `images/${modalKind}${modalStep}.jpg`;
    $("memeImage").alt = `${modalKind} ${modalStep}`;

}
function advanceMemeSlide() {
    if (!["lost", "win"].includes(modalKind)) return;
    modalStep = (modalStep % 3) + 1;
    updateMemeImage();
}
function openMeme(kind, step = 1, slideshow = false) {
    hideMeme(); hideChoices(); hideCompletion();
    modalKind = kind; modalStep = step;
    const heading = $("memeHeading");
    heading.textContent = kind === "lost" ? "YOU LOSE" : kind === "win" ? "YOU WIN" : "MISTAKE";
    heading.className = kind === "lost" ? "meme-heading-lost" :
        kind === "win" ? "meme-heading-win" : "meme-heading-mistake";
    $("memeHint").textContent = "PRESS ANY BUTTON TO WAKE";
    updateMemeImage();
    $("memeOverlay").classList.add("active");
    if (slideshow && kind !== "mistake") {
        memeSlideInterval = window.setInterval(advanceMemeSlide, MEME_CYCLE_MS);
    }
}
function hideMeme() {
    if (memeSlideInterval !== null) {
        window.clearInterval(memeSlideInterval);
        memeSlideInterval = null;
    }
    $("memeOverlay").classList.remove("active");
    modalKind = ""; modalStep = 0;
}
function closeMeme() {
    if (modalKind === "mistake") sendCommand("CMD:ACK_MISTAKE");
    else if (modalKind === "lost" || modalKind === "win") sendCommand("CMD:ACK_RESULT");
}
function hideChoices() { $("choiceOverlay").classList.remove("active"); }
function hideCompletion() { $("completionOverlay").classList.remove("active"); }
function updateChoiceHighlight() {
    for (const button of $("choiceButtons").children) {
        const side = button.dataset.side;
        const selected = side === choiceSide;
        button.classList.toggle("choice-selected", selected);
        button.classList.toggle("choice-armed", selected && choiceArmed);
        button.setAttribute("aria-pressed", selected ? "true" : "false");
    }

}
function openResultChoices() {
    const lost = gameStatus === "LOST";
    $("choiceHeading").textContent = lost ? "YOU LOSE" : "LEVEL COMPLETE !";
    const btns = $("choiceButtons");
    btns.replaceChildren();
    const sides = [
        { side: "LEFT", title: "BACK", pin: "PB5" },
        { side: "RIGHT", title: lost ? "PLAY AGAIN" : "NEXT LEVEL", pin: "PB4" }
    ];
    for (const {side, title, pin} of sides) {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.dataset.side = side;
        btn.className = `choice-option choice-${side.toLowerCase()}`;
        btn.innerHTML = `<span class="choice-option-title">${title}</span><small>${pin}</small>`;
        
        
        if (demoMode) {
            btn.addEventListener("mouseenter", () => sendCommand(`CMD:CHOICE:HOVER:${side}`));
            btn.addEventListener("focus", () => sendCommand(`CMD:CHOICE:HOVER:${side}`));
            btn.addEventListener("click", () => sendCommand(`CMD:CHOICE:${side}`));
        } else {
            btn.setAttribute("aria-disabled", "true");
            btn.tabIndex = -1;
        }
        btns.appendChild(btn);
    }
    $("choiceOverlay").classList.add("active");
    updateChoiceHighlight();
}
function showCompletion() {
    $("completionOverlay").classList.add("active");
}
function closeCompletion() { sendCommand("CMD:ACK_COMPLETE"); }


const demo = {
    state: "SELECT_LEVEL", size: 0, grid: [], givens: [], remaining: 300,
    row: 0, col: 0, number: 1, misses: 0, lastInput: Date.now(), light: 120,
    phase: "MEME", choice: "RIGHT", armed: false, lossReason: "MISTAKES"
};
const solved = {
    4: [[1,2,3,4],[3,4,1,2],[2,1,4,3],[4,3,2,1]],
    6: [[1,2,3,4,5,6],[4,5,6,1,2,3],[2,3,4,5,6,1],[5,6,1,2,3,4],[3,4,5,6,1,2],[6,1,2,3,4,5]],
    9: [[5,3,4,6,7,8,9,1,2],[6,7,2,1,9,5,3,4,8],[1,9,8,3,4,2,5,6,7],[8,5,9,7,6,1,4,2,3],[4,2,6,8,5,3,7,9,1],[7,1,3,9,2,4,8,5,6],[9,6,1,5,3,7,2,8,4],[2,8,7,4,1,9,6,3,5],[3,4,5,2,8,6,1,7,9]]
};
function demoEmit(type, ...parts) { handleMessage(`WEB:${type}${parts.length ? ":" + parts.join(":") : ""}`); }
function demoSnapshot() {
    if (demo.state === "SELECT_LEVEL" || demo.state === "MENU_SLEEP") {
        demoEmit("SCREEN", demo.state === "MENU_SLEEP" ? "SLEEP" : "MENU");
        demoEmit("STATUS", demo.state); return;
    }
    demoEmit("SCREEN", "GAME"); demoEmit("LEVEL", demo.size);
    demoEmit("BOARD", demo.size, demo.grid.flat().join(""));
    demoEmit("GIVEN", demo.size, demo.givens.flat().join(""));
    demoEmit("CURSOR", demo.row, demo.col); demoEmit("NUMBER", demo.number);
    demoEmit("TIME", demo.remaining); demoEmit("MISTAKES", demo.misses, 3);
    demoEmit("LUX", demo.light.toFixed(1));
    if (["WIN", "LOST"].includes(demo.state)) {
        if (demo.state === "LOST") demoEmit("LOSS_REASON", demo.lossReason || "MISTAKES");
        demoEmit("RESULT_PHASE", demo.phase);
        if (demo.phase === "CHOICE") demoEmit("CHOICE", demo.choice, demo.armed ? 1 : 0);
    }
    demoEmit("STATUS", demo.state);
}
function demoStart(size) {
    demo.size = size;
    
    demo.grid = solved[size].map(row => row.slice());
    const holes = size === 4 ? 7 : size === 6 ? 16 : 40;
    const cells = Array.from({length: size * size}, (_, i) => i);
    cells.sort(() => Math.random() - 0.5);
    for (const pos of cells.slice(0, holes)) demo.grid[Math.floor(pos / size)][pos % size] = 0;
    demo.givens = demo.grid.map(row => row.map(v => v ? 1 : 0));
    demo.row = demo.col = 0; demo.number = 1; demo.misses = 0;
    demo.remaining = 300; demo.state = "PLAYING"; demo.lastInput = Date.now();
    demo.phase = "MEME"; demo.choice = "RIGHT"; demo.armed = false; demo.lossReason = "MISTAKES";
    demoSnapshot();
}
function demoLegal(value) {
    const n = demo.size, r = demo.row, c = demo.col;
    const [br, bc] = blockDimensions(n);
    for (let i = 0; i < n; i++) {
        if (i !== c && demo.grid[r][i] === value) return false;
        if (i !== r && demo.grid[i][c] === value) return false;
    }
    for (let y = Math.floor(r/br)*br; y < (Math.floor(r/br)+1)*br; y++)
        for (let x = Math.floor(c/bc)*bc; x < (Math.floor(c/bc)+1)*bc; x++)
            if ((y !== r || x !== c) && demo.grid[y][x] === value) return false;
    return true;
}
function demoHandleCommand(cmd) {
    if (cmd === "CMD:SYNC") return demoSnapshot();
    if (demo.state === "MENU_SLEEP") {
        demo.state = "SELECT_LEVEL"; demo.lastInput = Date.now(); demoSnapshot(); return;
    }
    if (demo.state === "MISTAKE") {
        if (cmd === "CMD:ACK_MISTAKE") {
            demo.state = "PLAYING"; demo.lastInput = Date.now(); demoEmit("STATUS", demo.state);
        }
        return;
    }
    if (["WIN", "LOST"].includes(demo.state)) {
        if (cmd === "CMD:ACK_RESULT" && demo.phase === "MEME") {
            demo.phase = demo.state === "WIN" && demo.size === 9 ? "COMPLETE" : "CHOICE";
            demo.choice = "RIGHT"; demo.armed = false;
            demoEmit("RESULT_PHASE", demo.phase);
            if (demo.phase === "CHOICE") demoEmit("CHOICE", demo.choice, 0);
        } else if (cmd === "CMD:ACK_COMPLETE" && demo.phase === "COMPLETE") {
            demo.state = "SELECT_LEVEL"; demo.size = 0; demo.lastInput = Date.now(); demoSnapshot();
        } else if (demo.phase === "CHOICE") {
            const hover = cmd.startsWith("CMD:CHOICE:HOVER:");
            const side = hover ? cmd.substring("CMD:CHOICE:HOVER:".length) :
                cmd.startsWith("CMD:CHOICE:") ? cmd.substring("CMD:CHOICE:".length) : "";
            if (side === "LEFT" || side === "RIGHT") {
                if (hover) {
                    if (demo.choice !== side || demo.armed) {
                        demo.choice = side; demo.armed = false; demoEmit("CHOICE", side, 0);
                    }
                } else if (demo.choice === side && demo.armed) {
                    if (side === "LEFT") {
                        demo.state = "SELECT_LEVEL"; demo.size = 0; demo.lastInput = Date.now(); demoSnapshot();
                    } else if (demo.state === "LOST") demoStart(demo.size);
                    else if (demo.size < 9) demoStart(demo.size === 4 ? 6 : 9);
                } else {
                    demo.choice = side; demo.armed = true; demoEmit("CHOICE", side, 1);
                }
            }
        }
        return;
    }
    if (cmd === "CMD:MENU") { demo.state = "SELECT_LEVEL"; demo.size = 0; demo.lastInput = Date.now(); demoSnapshot(); return; }
    if (demo.state === "SELECT_LEVEL") {
        if (["CMD:LEVEL:4", "CMD:LEVEL:6", "CMD:LEVEL:9"].includes(cmd)) return demoStart(Number(cmd.split(":")[2]));
        return;
    }
    if (!["PLAYING", "PAUSED", "PAUSED_IDLE", "PAUSED_DARK"].includes(demo.state)) return;
    demo.lastInput = Date.now();
    if (cmd === "CMD:PAUSE") {
        if (demo.state === "PLAYING") demo.state = "PAUSED";
        else if (demo.light >= 50) demo.state = "PLAYING";
        demoEmit("STATUS", demo.state);
    } else if (demo.state === "PLAYING") {
        if (cmd === "CMD:COLUMN") { demo.col = (demo.col + 1) % demo.size; demoEmit("CURSOR", demo.row, demo.col); }
        if (cmd === "CMD:ROW") { demo.row = (demo.row + 1) % demo.size; demoEmit("CURSOR", demo.row, demo.col); }
        if (cmd === "CMD:CONFIRM") {
            if (demo.givens[demo.row][demo.col]) { demoEmit("FEEDBACK", "FIXED"); return; }
            if (!demoLegal(demo.number)) {
                demo.misses++; demoEmit("MISTAKES", demo.misses, 3);
                demo.state = demo.misses >= 3 ? "LOST" : "MISTAKE";
                if (demo.state === "LOST") {
                    demo.phase = "MEME"; demo.lossReason = "MISTAKES";
                    demoEmit("LOSS_REASON", demo.lossReason);
                    demoEmit("RESULT_PHASE", demo.phase);
                }
                demoEmit("STATUS", demo.state);
                demoEmit("FEEDBACK", demo.misses >= 3 ? "LOST" : "WRONG");
            } else {
                demo.grid[demo.row][demo.col] = demo.number;
                demoEmit("BOARD", demo.size, demo.grid.flat().join(""));
                if (demo.grid.every(row => row.every(v => v !== 0))) {
                    demo.state = "WIN"; demo.phase = "MEME";
                    demoEmit("RESULT_PHASE", demo.phase); demoEmit("STATUS", "WIN"); demoEmit("FEEDBACK", "WIN");
                } else demoEmit("FEEDBACK", "CORRECT");
            }
        }
    }
}
function changeDemoNumber(value) {
    if (!demoMode || !demo.size || demo.state !== "PLAYING") return;
    demo.number = Math.max(1, Math.min(demo.size, Number(value)));
    demo.lastInput = Date.now(); demoEmit("NUMBER", demo.number);
}
function demoForce(type) {
    if (!demoMode) return;
    if (type === "sleep") { demo.state = "MENU_SLEEP"; demoSnapshot(); }
    if (type === "idle" && demo.state === "PLAYING") { demo.state = "PAUSED_IDLE"; demoEmit("STATUS", demo.state); }
    if (type === "dark" && ["PLAYING", "PAUSED"].includes(demo.state)) { demo.light = 10; demo.state = "PAUSED_DARK"; demoEmit("LUX", 10); demoEmit("STATUS", demo.state); }
    if (type === "bright") { demo.light = 120; demoEmit("LUX", 120); if (demo.state === "PAUSED_DARK") { demo.state = "PAUSED"; demoEmit("STATUS", demo.state); } }
    if (type === "mistake" && demo.state === "PLAYING") {
        demo.misses++; demoEmit("MISTAKES", demo.misses, 3);
        demo.state = demo.misses >= 3 ? "LOST" : "MISTAKE";
        if (demo.state === "LOST") {
            demo.phase = "MEME"; demo.lossReason = "MISTAKES";
            demoEmit("LOSS_REASON", demo.lossReason); demoEmit("RESULT_PHASE", demo.phase);
        }
        demoEmit("STATUS", demo.state);
    }
    if (type === "win" && demo.size) {
        demo.state = "WIN"; demo.phase = "MEME";
        demoEmit("RESULT_PHASE", demo.phase); demoEmit("STATUS", "WIN");
    }
    if (type === "lost" && demo.size) {
        demo.state = "LOST"; demo.phase = "MEME";
        demoEmit("LOSS_REASON", demo.lossReason);
        demoEmit("RESULT_PHASE", demo.phase); demoEmit("STATUS", "LOST");
    }
}
function demoClockTick() {
    if (!demoMode) return;
    if (demo.state === "SELECT_LEVEL" && Date.now() - demo.lastInput >= 300000) return demoForce("sleep");
    if (demo.state === "PLAYING") {
        if (Date.now() - demo.lastInput >= 75000) return demoForce("idle");
        demo.remaining--; demoEmit("TIME", demo.remaining);
        if (demo.remaining <= 0) {
            demo.lossReason = "TIMEOUT";
            return demoForce("lost");
        }
    }
}
function setupDemoTools() {
    $("demoTools").hidden = false;
    const actions = [
        ["Sleep", "sleep"], ["Idle pause", "idle"], ["Dark", "dark"],
        ["Bright", "bright"], ["Mistake", "mistake"], ["Win", "win"], ["Lose", "lost"]
    ];
    for (const [label, event] of actions) {
        const button = document.createElement("button"); button.textContent = label;
        button.addEventListener("click", () => demoForce(event)); $("demoTools").appendChild(button);
    }
    const number = document.createElement("input");
    number.type = "number"; number.min = "1"; number.max = "9";
    number.value = "1"; number.title = "Demo number (simulated potentiometer)";
    number.addEventListener("input", e => changeDemoNumber(e.target.value));
    $("demoTools").appendChild(number);
    setInterval(demoClockTick, 1000);
}


function initializeViewOnlyControls() {
    document.body.classList.toggle("demo-mode", demoMode);
    document.body.classList.toggle("hardware-display-only", !demoMode);
    document.querySelectorAll("[data-demo-command], [data-demo-action]").forEach(button => {
        if (!demoMode) {
            button.setAttribute("aria-disabled", "true");
            button.tabIndex = -1;
            return;
        }
        button.addEventListener("click", () => {
            if (button.dataset.demoCommand) sendCommand(button.dataset.demoCommand);
            else if (button.dataset.demoAction === "wake") wakeScreen();
            else if (button.dataset.demoAction === "close-meme") closeMeme();
            else if (button.dataset.demoAction === "close-completion") closeCompletion();
        });
    });
}

window.addEventListener("resize", drawLabels);
document.addEventListener("keydown", event => {
    
    if (!demoMode || event.repeat) return;
    if (activeScreen === "SLEEP") {
        wakeScreen();
    } else if ($("memeOverlay").classList.contains("active")) {
        closeMeme();
    } else if ($("completionOverlay").classList.contains("active")) {
        closeCompletion();
    } else if ($("choiceOverlay").classList.contains("active")) {
        if (["ArrowLeft", "a", "A"].includes(event.key)) sendCommand("CMD:CHOICE:LEFT");
        if (["ArrowRight", "d", "D"].includes(event.key)) sendCommand("CMD:CHOICE:RIGHT");
    }
});
document.addEventListener("DOMContentLoaded", () => {
    initializeViewOnlyControls();
    
    
    connectionIntroFinished = demoMode;
    updateConnectionText(); updateSelectionPanel(); updatePotentiometer();
    updateMistakes(); updateTime(300);
    if (demoMode) {
        serialConnected = true; updateConnectionText(); setupDemoTools();
        const demoLevel = Number(new URLSearchParams(location.search).get("level"));
        if (sizes.includes(demoLevel)) demoStart(demoLevel);
        else demoSnapshot();
        renderAppScreen();
    } else connectWebSocket();
});
