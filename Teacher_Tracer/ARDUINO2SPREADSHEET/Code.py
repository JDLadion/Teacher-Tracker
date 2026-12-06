"""
Teacher Tracker - PC bridge (LCD version)
Reads scans from the Arduino over USB and sends them to your Google Sheet
(through the Apps Script web app). Replies to the Arduino with the teacher's
name so the LCD can greet them. Also keeps a local backup CSV.

Install once:   pip install pyserial requests
Run:            python teacher_location_bridge.py

Close the Arduino Serial Monitor first (only one program can use the port).
Keep this script running while the reader is in use.
"""

import csv
import os
import sys
import time
import unicodedata
from datetime import datetime

import requests
import serial

# ---------- SETTINGS ----------
PORT = "COM5"                          # Arduino IDE: Tools > Port
BAUD = 9600
WEB_APP_URL = "https://script.google.com/macros/s/AKfycby04Sh1x5vwrGrGiRYbQN5HVbWzDjPxTMi5oDGNJK2Disr1FArpup1mpEwG7scXjMKV9w/exec"
BACKUP_FILE = "scan_backup.csv"
# ------------------------------


def lcd_text(text):
    """The LCD can only show plain ASCII, 16 characters per line."""
    plain = unicodedata.normalize("NFKD", str(text)).encode("ascii", "ignore").decode()
    return plain[:16]


def reply(ser, ok, text):
    ser.write(f"{'G' if ok else 'R'},{lcd_text(text)}\n".encode())


def backup(reader, uid, result):
    new_file = not os.path.exists(BACKUP_FILE)
    with open(BACKUP_FILE, "a", newline="") as f:
        w = csv.writer(f)
        if new_file:
            w.writerow(["Timestamp", "Reader", "UID", "Result"])
        w.writerow([datetime.now().isoformat(timespec="seconds"), reader, uid, result])


def send_scan(reader, uid):
    resp = requests.post(WEB_APP_URL, json={"reader": reader, "uid": uid}, timeout=20)
    try:
        return resp.json()
    except ValueError:
        return {"status": "error", "detail": resp.text[:150]}


def main():
    if "PASTE_YOUR" in WEB_APP_URL:
        print("Set WEB_APP_URL at the top of the script first.")
        sys.exit(1)

    try:
        ser = serial.Serial(PORT, BAUD, timeout=1)
    except serial.SerialException as e:
        print(f"Cannot open {PORT}: {e}")
        print("Check the port name and close the Arduino Serial Monitor.")
        sys.exit(1)

    time.sleep(2)  # the Uno restarts when the port opens
    print(f"Listening on {PORT}. Press Ctrl+C to stop.")

    while True:
        line = ser.readline().decode("utf-8", errors="ignore").strip()
        if not line.startswith("SCAN,"):
            if line:
                print(line)
            continue

        try:
            _, reader, uid = line.split(",")
        except ValueError:
            continue

        try:
            result = send_scan(reader, uid)
        except Exception as e:
            print(f"Reader {reader}, {uid}: could not reach Google ({e})")
            backup(reader, uid, "offline")
            reply(ser, False, "No internet")
            continue

        status = result.get("status")
        if status == "ok":
            print(f"{result['teacher']} -> {result['location']}")
            backup(reader, uid, "ok")
            reply(ser, True, result["teacher"])
        elif status == "unknown":
            print(f"Unknown card {uid}. Add it to the Teachers sheet.")
            backup(reader, uid, "unknown")
            reply(ser, False, "Unknown card")
        elif status == "no_location":
            print(f"Reader {reader} has no row in the Locations tab.")
            backup(reader, uid, "no_location")
            reply(ser, False, "Reader not set")
        else:
            print(f"Problem: {result}")
            backup(reader, uid, "error")
            reply(ser, False, "Sheet error")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")