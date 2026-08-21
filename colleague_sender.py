#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# 用法：先 pip install paho-mqtt，然后：
#   python colleague_sender.py                    # 发默认消息
#   python colleague_sender.py "要发的消息"        # 发指定消息
import sys

import paho.mqtt.publish as publish

BROKER = "192.168.1.102"  # 跑 Mosquitto 的电脑 IP，按需修改
TOPIC = "device/speak"

# 不带参数运行时，发送这条默认消息
DEFAULT_MSG = "请只复述，今日推荐菜品：红烧肉，清蒸鱼，时令蔬菜"

msg = " ".join(sys.argv[1:]) if len(sys.argv) > 1 else DEFAULT_MSG

publish.single(TOPIC, msg, hostname=BROKER, port=1883)
print(f"已发送: {msg}")
