"""Supervise exactly one interactive Relay agent inside its own terminal."""
import ctypes
import os
from pathlib import Path
import select
import signal
import subprocess
import sys

def complete(ticket):
    board = ticket.parent.parent
    done = board/'done'/ticket.name
    return (done.is_file() and not done.is_symlink() and
            not any(os.path.lexists(board/state/ticket.name)
                    for state in ('ready', 'doing', 'blocked')))

def supervise(ticket, argv, grace=8):
    # Subscribe before launch, so even a very fast ticket move is observed.
    libc = ctypes.CDLL(None, use_errno=True)
    changes = libc.inotify_init1(os.O_CLOEXEC | os.O_NONBLOCK)
    if changes < 0:
        raise OSError(ctypes.get_errno(), 'Cannot watch ticket board')
    try:
        for state in ('ready', 'doing', 'done', 'blocked'):
            folder = ticket.parent.parent/state
            if libc.inotify_add_watch(changes, os.fsencode(folder), 0x0FCF) < 0:
                raise OSError(ctypes.get_errno(), 'Cannot watch '+str(folder))
        agent = subprocess.Popen(argv)
        # Ctrl+C belongs to the interactive CLI, which shares our foreground group.
        signal.signal(signal.SIGINT, signal.SIG_IGN)
        fd = os.pidfd_open(agent.pid)
        try:
            while True:
                timeout = grace if complete(ticket) else None
                readable = select.select([fd, changes], [], [], timeout)[0]
                if fd in readable:
                    return agent.wait()
                if changes in readable:
                    os.read(changes, 65536)
                    continue
                if not complete(ticket):
                    continue
                # Leave a session alone while it still has tool processes.
                tasks = Path(f'/proc/{agent.pid}/task')
                try:
                    if any(f.read_text().strip() for f in tasks.glob('*/children')):
                        continue
                except FileNotFoundError:
                    continue
                if agent.poll() is not None:
                    return agent.returncode
                signal.pidfd_send_signal(fd, signal.SIGTERM)
                result = agent.wait()
                if result in (0, -signal.SIGTERM, 143) and complete(ticket):
                    return 0
                return result
        finally:
            os.close(fd)
    finally:
        os.close(changes)

if __name__ == '__main__':
    sys.exit(supervise(Path(sys.argv[1]), sys.argv[2:]))
