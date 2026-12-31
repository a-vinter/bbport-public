"""Bounded logs for game launches; the GTK text buffer only keeps recent lines."""
import logging
from logging.handlers import RotatingFileHandler
from pathlib import Path
import os
import time


class SessionLog:
    def __init__(self, directory, *, max_bytes=2 * 1024 * 1024, keep_sessions=5):
        directory = Path(directory)
        directory.mkdir(parents=True, exist_ok=True)
        self.path = directory / f"bbport-session-{time.time_ns():020d}-{os.getpid()}.log"
        self.handler = RotatingFileHandler(self.path, maxBytes=max_bytes, backupCount=1,
                                          encoding="utf-8")
        self.handler.setFormatter(logging.Formatter("%(message)s"))
        self.closed = False
        sessions = sorted(directory.glob("bbport-session-*.log"))
        for old in sessions[:-keep_sessions]:
            old.unlink(missing_ok=True)
            Path(str(old) + ".1").unlink(missing_ok=True)

    def write(self, text):
        if self.closed:
            return
        record = logging.LogRecord("bbport-session", logging.INFO, "", 0,
                                   text.rstrip("\n"), (), None)
        self.handler.handle(record)  # StreamHandler flushes every record, including faults.

    def close(self):
        self.closed = True
        self.handler.close()
