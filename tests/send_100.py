"""1/1 硬检查点：连发 100 条 telemetry 不丢 + 半包能拼。
用法：平台先启动监听 9000 端口（界面程序），再运行本脚本。
预期：应用输出里出现 register 1 条 + telemetry 100 条，状态栏"已接收 101 条"、在线 1 台。
"""
import json
import socket
import time

HOST, PORT = "127.0.0.1", 9000
DEVICE_ID = "test-001"
TELEMETRY_COUNT = 100


def line(device_id, msg_type, seq, payload):
    body = {
        "device_id": device_id,
        "msg_type": msg_type,
        "seq": seq,
        "timestamp": int(time.time() * 1000),
        "payload": payload,
    }
    return (json.dumps(body, ensure_ascii=False, separators=(",", ":")) + "\n").encode("utf-8")


def main():
    sock = socket.create_connection((HOST, PORT), timeout=5)
    sock.sendall(line(DEVICE_ID, "register", 1, {
        "name": "100条测试设备",
        "firmware": "1.0",
        "interval_ms": 1000,
    }))

    # 第 1~99 条：正常整帧连续发送（让操作系统合并成几块到达，顺便压一下粘包处理）
    for seq in range(1, TELEMETRY_COUNT):
        sock.sendall(line(DEVICE_ID, "telemetry", seq, {
            "temperature": round(20.0 + seq / 10.0, 1),
            "humidity": 50,
            "voltage": 3.7,
        }))

    # 第 100 条：故意拆成两段、间隔 30ms 发送，验证半包拼接
    frame = line(DEVICE_ID, "telemetry", TELEMETRY_COUNT, {
        "temperature": 30.0,
        "humidity": 60,
        "voltage": 3.8,
    })
    cut = len(frame) // 2
    sock.sendall(frame[:cut])
    time.sleep(0.03)
    sock.sendall(frame[cut:])

    print(f"已发送：register 1 条 + telemetry {TELEMETRY_COUNT} 条"
          f"（其中 seq={TELEMETRY_COUNT} 拆成两段发送）")
    time.sleep(0.5)
    sock.close()


if __name__ == "__main__":
    main()
