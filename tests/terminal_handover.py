"""Desktop integration check. Opens real foot windows with a fake agy."""
import os, json, subprocess, tempfile
from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    fake=root/'agy'
    fake.write_text("""#!/bin/bash
set -eu
if [[ " $* " == *" -p "* ]]; then echo "headless mode cannot prompt for, so it was auto-denied." >&2; exit 0; fi
cd .codex-relay/*
for ticket in board/doing/*.md; do
    if [[ $ticket == *T000* ]]; then
        echo 'Role: builder' >board/ready/T001-build.md
    fi
    mv "$ticket" board/done/
done
exec sleep 60
""")
    fake.chmod(0o700)
    team={role:{'agent':'Antigravity'} for role in ('planner','builder')}
    team['_policy']={'mode':'trusted'}
    data=[tmp,'Terminal integration check',2,{},team,(src/'handover.py').read_text()]
    subprocess.run(['/usr/bin/python3','-I','-u',str(src/'runner.py')],input=json.dumps(data)+'\n',
                   text=True,cwd=tmp,check=True,timeout=35,env={**os.environ,'PATH':tmp+':/usr/bin'})
    assert len(list(root.glob('.codex-relay/*/board/done/*.md')))==2
