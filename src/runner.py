import fcntl, hashlib, json, os, subprocess, sys
from pathlib import Path

def command(config, instruction):
    agent = config.get('agent', 'Codex')
    model = config.get('model', '').strip()
    level = config.get('level', 'Default')
    args, flag = {
        'Codex': (['codex','exec','--sandbox','workspace-write','--skip-git-repo-check'], '-c'),
        'Antigravity': (['agy','--sandbox','--mode','accept-edits'], '--effort'),
        'Claude': (['claude','--permission-mode','acceptEdits'], '--effort'),
        'Grok': (['grok'], '--reasoning-effort'),
        'Pi': (['pi','--tools','read,edit,write,grep,find,ls'], '--thinking')
    }[agent]
    if model:
        if model.startswith('-'):
            raise ValueError('Invalid model ID')
        args.extend(['--model', model])
    if level != 'Default':
        if level not in ('low','medium','high','xhigh','max','minimal','off','none'):
            raise ValueError('Invalid effort')
        args.extend([flag, 'model_reasoning_effort="'+level+'"' if agent=='Codex' else level])
    if agent != 'Codex':
        args.append('-p')
    return args+[instruction]

def status(message):
    print(message, file=sys.stderr, flush=True)

def interactive(config, instruction):
    args = command(config, instruction)
    if args[0] == 'codex':
        args = ['codex','--ask-for-approval','on-request','--sandbox','workspace-write'] + args[5:]
    elif args[0] == 'agy':
        args = ['agy','--sandbox'] + args[4:-2] + ['-i', instruction]
    elif args[0] == 'claude':
        args = ['claude','--permission-mode','default'] + args[3:-2] + [instruction]
    elif args[0] == 'grok':
        args = args[:-2] + [instruction]
    else:
        raise ValueError('Pi has no interactive approval support in Relay.')
    return ['foot','--title=Relay review','--'] + args

def execute(config, instruction, ticket, board, policy, supervisor):
    agent = config.get('agent','Codex')
    mode = policy.get('mode','interactive') if agent == 'Antigravity' else 'normal'
    action = 'review' if mode == 'interactive' else 'retry'
    fallback_used = False
    review_opened = False
    while True:
        if action == 'codex':
            config, agent, action = {}, 'Codex', 'retry'
        review = action == 'review' or (agent == 'Antigravity' and mode == 'interactive')
        denied = False
        if review:
            review_opened = True
            print('Review commands in the terminal.', 'Completed tickets hand over automatically.' if policy.get('handover',True) else 'Exit the agent when finished.')
        status('terminal' if review else 'running')
        print(f'{agent} · {ticket.name}')
        try:
            if review:
                args = interactive(config, instruction)
                if supervisor and policy.get('handover',True):
                    args[3:3] = ['/usr/bin/python3','-I','-c',supervisor,str(ticket)]
                with subprocess.Popen(args,stdin=subprocess.DEVNULL,stderr=subprocess.STDOUT) as terminal:
                    status("pid:"+str(terminal.pid))
                    code = terminal.wait()
            else:
                args = command(config,instruction)
                if agent == 'Antigravity' and mode == 'trusted':
                    rules = [f'command({name})' for name in ('pwd','ls') if policy.get(name) is True]
                    if rules:
                        args[1:1] = ['--settings',json.dumps({'permissions':{'allow':rules}})]
                with subprocess.Popen(args,stdin=subprocess.DEVNULL,
                                      stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                      text=True,errors='replace') as proc:
                    for line in proc.stdout:
                        if agent == 'Antigravity' and 'headless mode cannot prompt' in line and 'auto-denied' in line:
                            denied = True
                            print('Antigravity could not ask for permission in unattended mode.')
                        else:
                            print(line,end='')
                    code = proc.wait()
        except OSError as error:
            print(f'Could not start {agent}: {error}')
            code = 127
        blocked = board/'blocked'/ticket.name
        done = board/'done'/ticket.name
        if blocked.is_file():
            print(f'Human input required. Read {blocked}, answer in the ticket and move it to board/ready before continuing.')
            status('blocked')
            return False
        if done.is_file() and not ticket.exists():
            if code:
                print(f'{agent} exited with code {code} after marking the ticket done. Check the output before continuing.')
                status('failed')
                return False
            return True
        if not ticket.is_file() or ticket.is_symlink():
            raise ValueError(f'Check the board. Missing or invalid ticket: {ticket}')
        print(f'\n{agent} exited with code {code}. {ticket.name} is unfinished.')
        if denied:
            if mode == 'fallback' and not fallback_used:
                print('Using the authorised Codex fallback once for this ticket.')
                fallback_used = True
                action = 'codex'
                continue
            if not review_opened:
                print('Opening interactive review for this ticket. Check for partial work before approving commands.')
                status('review-needed')
                action = 'review'
                continue
            print('Choose Review and resume to approve commands in a new terminal session.')
            status('approval')
        else:
            status('pending:'+agent)
        print('Check the output above for permissions, model or login errors. Retrying may repeat partial work.')
        if agent == 'Antigravity':
            print('Unattended mode may decline Bash requests. Review opens a fresh interactive attempt.')
        action = sys.stdin.readline().strip()
        if action not in ('retry','review','codex'):
            raise ValueError('Run interrupted. The ticket is saved.')

def run(folder, prompt, limit, templates, team=None, supervisor=None):
    team = team or {}
    root = Path(folder).expanduser().resolve(strict=True)
    if not root.is_dir() or root in (Path('/'), Path.home()) or not prompt.strip():
        raise ValueError("Choose a project subfolder and enter a prompt.")
    os.umask(0o077)
    os.chdir(root)
    lock = os.open('.', os.O_RDONLY)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        job = Path('.codex-relay') / hashlib.sha256(prompt.encode()).hexdigest()[:16]
        board = job/'board'
        for path in [job.parent, job, job/'roles', job/'work', board, *(board/x for x in ('ready','doing','done','blocked'))]:
            if path.is_symlink():
                raise ValueError(f'Unexpected link at {path}')
            path.mkdir(exist_ok=True)
        for name, body in {**templates, 'PROJECT.md':'# Goal\n'+prompt}.items():
            file = job/name
            if not file.exists():
                with file.open('x') as out:
                    out.write(body)
            elif file.is_symlink() or file.read_text()!=body:
                raise ValueError(f'Unexpected changes in {file}')
        print(f'Run folder: {job}')
        status('board:'+str(board.resolve()))
        for ticket in (board/'doing').glob('*.md'):
            target = board/'ready'/ticket.name
            if target.exists():
                raise ValueError('Duplicate ticket '+ticket.name)
            ticket.rename(target)
        if not any(board.glob('*/*.md')):
            (board/'ready/T000-1-plan.md').write_text('Role: planner\nTask: T000\nAttempt: 1\nRead: PROJECT.md\n')
        for i in range(limit):
            tickets = sorted((board/'ready').glob('*.md'))
            if not tickets:
                break
            ticket = tickets[0].rename(board/'doing'/tickets[0].name)
            status('ticket:'+ticket.name)
            if ticket.is_symlink():
                raise ValueError('Invalid ticket link')
            role = next((line.split(':',1)[1].strip().lower() for line in ticket.read_text().splitlines()
                         if line.lower().startswith('role:')), '')
            if role not in ('planner','researcher','builder','reviewer','verifier'):
                raise ValueError('Missing or unknown ticket role')
            config = team.get(role, {})
            print(f"Agent {i+1}/{limit} · {role} · {config.get('agent','Codex')} · {config.get('level','Default')} · {ticket.name}")
            instruction = (f'Read and follow {job}/AGENTS.md. Handle only {ticket}. '
                f'All relay paths (roles, board, work, PROJECT.md) are relative to {job}. '
                'The project to edit is the current working directory. Respect project instructions. '
                'Keep relay bookkeeping separate from project deliverables. Do not spawn agents.')
            instruction += ' Finish all work and create follow-up tickets before moving your ticket to done as the final action.'
            if not execute(config, instruction, ticket, board, team.get('_policy',{}), supervisor):
                return
        for state in ('done','blocked','ready'):
            files = list((board/state).glob('*.md'))
            print(f'{state.title()}: {len(files)}')
            if state=='blocked':
                for f in files:
                    print(f)
        if any((board/'ready').glob('*.md')):
            print('Press Go again to continue.')
        status('blocked' if any((board/'blocked').glob('*.md')) else
               'limit' if any((board/'ready').glob('*.md')) else 'complete')
    finally:
        os.close(lock)
if __name__=='__main__':
    try:
        run(*json.loads(sys.stdin.readline()))
    except BlockingIOError:
        print('Another relay is running in this folder. Choose a separate project.')
        sys.exit(1)
    except Exception as error:
        print(str(error))
        sys.exit(1)
