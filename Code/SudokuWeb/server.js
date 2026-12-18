const express = require("express");
const http = require("http");
const path = require("path");
const { SerialPort } = require("serialport");
const { ReadlineParser } = require("@serialport/parser-readline");
const { WebSocketServer, WebSocket } = require("ws");

const WEB_PORT = Number(process.env.WEB_PORT || 3000);
const BAUD_RATE = 115200;
const MANUAL_SERIAL_PORT = process.env.SERIAL_PORT || "";

const app = express();
app.use(express.static(__dirname));

const server = http.createServer(app);
const wss = new WebSocketServer({ server });

let serial = null;
let parser = null;
let openingSerial = false;
let shuttingDown = false;

function broadcast(message) {
    for (const client of wss.clients) {
        if (client.readyState === WebSocket.OPEN) {
            client.send(message);
        }
    }
}

function writeSerial(line) {
    if (!serial || !serial.isOpen) return false;
    serial.write(`${line}\r\n`);
    return true;
}

async function findSerialPath() {
    if (MANUAL_SERIAL_PORT) return MANUAL_SERIAL_PORT;

    const ports = await SerialPort.list();
    const match = ports.find((p) => {
        const text = [p.path, p.manufacturer, p.friendlyName, p.pnpId, p.vendorId, p.productId]
            .filter(Boolean)
            .join(" ");
        return /STMicro|ST-LINK|STLink|STM32/i.test(text);
    });

    if (match) return match.path;

    if (ports.length === 1) return ports[0].path;
    return null;
}

async function openSerial() {
    if (shuttingDown || openingSerial) return;
    if (serial && serial.isOpen) return;
    openingSerial = true;

    let serialPath;
    try {
        serialPath = await findSerialPath();
    } catch (error) {
        console.log("[SERIAL] Cannot list ports:", error.message);
        openingSerial = false;
        return;
    }

    if (!serialPath) {
        console.log("[SERIAL] ST-LINK Virtual COM Port not found");
        console.log("[SERIAL] You can force it with: set SERIAL_PORT=COM9 && node server.js");
        openingSerial = false;
        return;
    }

    console.log(`[SERIAL] Connecting to ${serialPath} ...`);

    serial = new SerialPort({
        path: serialPath,
        baudRate: BAUD_RATE,
        dataBits: 8,
        parity: "none",
        stopBits: 1,
        autoOpen: false
    });

    parser = serial.pipe(new ReadlineParser({ delimiter: "\n" }));

    parser.on("data", (data) => {
        const message = String(data).trim();
        if (!message) return;
        console.log("[STM32] ->", message);
        broadcast(message);
    });

    serial.on("open", () => {
        openingSerial = false;
        console.log("=====================================");
        console.log("STM32 SERIAL CONNECTED");
        console.log("Port :", serialPath);
        console.log("Baud :", BAUD_RATE);
        console.log("=====================================");
        broadcast("SERIAL:CONNECTED");

        setTimeout(() => writeSerial("CMD:SYNC"), 250);
    });

    serial.on("close", () => {
        console.log("[SERIAL] STM32 disconnected");
        broadcast("SERIAL:DISCONNECTED");
        openingSerial = false;
    });

    serial.on("error", (error) => {
        console.log("[SERIAL ERROR]", error.message);
        broadcast("SERIAL:ERROR");
    });

    serial.open((error) => {
        openingSerial = false;
        if (error) {
            console.log(`[SERIAL] Cannot open ${serialPath}: ${error.message}`);
            broadcast("SERIAL:ERROR");
        }
    });
}

wss.on("connection", (socket) => {
    console.log("[WEB] Browser connected");
    socket.send("SERVER:CONNECTED");

    if (serial && serial.isOpen) {
        socket.send("SERIAL:CONNECTED");
        setTimeout(() => writeSerial("CMD:SYNC"), 100);
    } else {
        socket.send("SERIAL:DISCONNECTED");
        openSerial(); 
    }

    socket.on("message", (data) => {
        const message = data.toString().trim();
        if (!message) return;

        console.log("[WEB] ->", message);

        if (message === "SERVER:RECONNECT") {
            openSerial(); 
            return;
        }


        if (message === "CMD:SYNC") {
            if (!writeSerial("CMD:SYNC")) {
                socket.send("SERIAL:DISCONNECTED");
            }
        } else {
            console.warn("[WEB] Blocked browser command:", message);
        }
    });
});

server.listen(WEB_PORT, "127.0.0.1", () => {
    console.log("=====================================");
    console.log("SMART SUDOKU WEB SERVER");
    console.log(`http://localhost:${WEB_PORT}`);
    console.log("=====================================");
    openSerial();
});

function shutdown() {
    if (shuttingDown) return;
    shuttingDown = true;
    console.log("\nClosing Smart Sudoku Server...");


    for (const client of wss.clients) {
        try { client.close(); } catch (_) {}
    }

    if (serial && serial.isOpen) {
        serial.close(() => {
            server.close(() => process.exit(0));
        });
    } else {
        server.close(() => process.exit(0));
    }

    setTimeout(() => process.exit(0), 1000);
}

process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);
