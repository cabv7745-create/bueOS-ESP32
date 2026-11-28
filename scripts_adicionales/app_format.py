"""Shared, bounded BUE1 package validator; no code execution."""
import re
NAME = re.compile(r'[A-Za-z0-9_-][A-Za-z0-9_.-]{0,43}\.bue\Z')
def validate(data):
    if not 5 <= len(data) <= 8192 or not data.startswith(b'BUE1\n'):
        raise ValueError('Expected BUE1 package, at most 8192 bytes')
    lines = data.decode('ascii').splitlines()[1:]
    if len(lines) > 512: raise ValueError('Maximum 512 instructions')
    counts = {'TEXT':3,'MOVE':2,'WAIT':1,'COLOR':1,'CLEAR':1,'RECT':5,'CIRCLE':4,'INPUT':2,'LINE':5}
    for num, line in enumerate(lines, 2):
        if not line.strip(): continue
        parts = line.split(); op = parts[0]
        try:
            if len(line)>126: raise ValueError('Line too long')
            if op in counts:
                if op=='TEXT':
                    if len(parts)<4: raise ValueError('TEXT x y message')
                    int(parts[1]);int(parts[2])
                else:
                    if len(parts)-1!=counts[op]: raise ValueError('Wrong argument count')
                    values=list(map(int,parts[1:]))
                    if any(abs(v)>65535 for v in values): raise ValueError('Number out of range')
                    if op=='WAIT' and not 0<=values[0]<=10000: raise ValueError('WAIT 0..10000')
            elif op=='PCGAME':
                if parts!=['PCGAME','LUANTI']: raise ValueError('Only PCGAME LUANTI supported')
            elif op=='WEB':
                if len(parts)!=2 or not parts[1].startswith('http://') or len(parts[1])>110: raise ValueError('WEB needs HTTP URL')
            elif op=='SAVE':
                if len(parts)<2: raise ValueError('SAVE needs text')
            elif op=='WIFI':
                if parts[1:] not in [['STATUS'],['CONNECT'],['DISCONNECT']]: raise ValueError('Unknown WiFi operation')
            elif op not in ('EMULATOR','END','YIELD','WAIT_TOUCH','PRINT_INPUT','GAME','CLOCK','RANDOM') or len(parts)!=1:
                raise ValueError('Unknown instruction')
        except (ValueError,IndexError) as exc: raise ValueError(f'Line {num}: {exc}') from exc
    if not lines or lines[-1]!='END': raise ValueError('Last block must be END')
    return data
