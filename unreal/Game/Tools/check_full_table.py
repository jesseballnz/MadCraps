"""Check the entire printed layout including the two half-annuli on each end."""
from pathlib import Path
import math
import re

src = Path(__file__).resolve().parents[1] / 'Source/MadCraps'
rules = src.parents[2] / 'MadCrapsRules/Source/MadCrapsRules/Public/CrapsTableTypes.h'
enum = rules.read_text().split('enum class ECrapsBetZone')[1].split('};')[0]
expected = {z for z in re.findall(r'(\w+)\s+UMETA', enum)
            if z != 'None' and not re.fullmatch(r'(Dont)?ComeOn\d+', z)}
spots = []
for line in (src / 'PrintedSpots.inl').read_text().splitlines():
    zone = line.split('::')[1].split(',')[0]
    values = [float(n) for n in re.findall(r',(-?\d+\.\d+)f', line)]
    assert len(values) in (4, 6)
    spots.append((zone, *values))


def check():
    printed = {s[0] for s in spots}
    assert len(expected) == 84 and printed == expected, printed ^ expected
    rects = [s for s in spots if len(s) == 5]
    rings = [s for s in spots if len(s) == 7]
    assert len(rects) == 123 and len(rings) == 4
    for sign in (-1, 1):
        assert sorted((a, b, z) for z, x, _, _, _, a, b in rings if x*sign > 0) == [
            (31, 39.5, 'DontPass'), (39.5, 54, 'PassLine')]
    for i, (z, x, y, w, h) in enumerate(rects):
        outer = abs(x) + w/2 - 137.5
        height = abs(y) + h/2
        # The most distant corner determines clearance for a convex rectangle.
        if outer > 0:
            assert math.hypot(outer, height) < 30.5, (z, x, y)
        assert height <= 55, (z, x, y)
        for other, u, v, a, b in rects[:i]:
            assert abs(x-u) >= (w+a)/2-.001 or abs(y-v) >= (h+b)/2-.001, (z, other)
    print('84 bet types, 127 regions: enum, rail, curved line and rectangle clearance passed')


def check_wagers():
    """Exercise actual manager methods using the same actor stubs as check_shared."""
    import subprocess
    import tempfile
    helper = Path(__file__).with_name('check_session.py')
    harness = {'__file__': str(helper)}
    exec(helper.read_text().split('with tempfile.TemporaryDirectory()')[0], harness)
    code = harness['code'].split('int main(){')[0] + 'int main(){using Z=ECrapsBetZone;\n'
    for zone in sorted(expected):
        code += '{ ACrapsTableManager m;\n'
        if zone in ('PassLineOdds', 'DontPassOdds'):
            code += f'assert(m.PlaceBet(Z::{zone[:-4]},10,0));m.SubmitRoll(2,2);\n'
        elif zone in ('Come', 'DontCome'):
            code += 'm.SubmitRoll(2,2);\n'
        elif 'ComeOdds' in zone:
            parent, number = zone.split('Odds')
            n = int(number)
            code += 'm.SubmitRoll(3,3);' if n == 4 else 'm.SubmitRoll(2,2);'
            code += f'assert(m.PlaceBet(Z::{parent},10,0));m.SubmitRoll({n//2},{n-n//2});\n'
        code += f'assert(m.PlaceBet(Z::{zone},10,0));assert(m.ActiveBets.back().Zone==Z::{zone});}}\n'
    with tempfile.TemporaryDirectory() as d:
        path = Path(d)/'wagers.cpp'
        path.write_text(code + '}')
        out = Path(d)/'wagers'
        subprocess.run(['clang++', '-std=c++17', path, '-o', out], check=True)
        subprocess.run([out], check=True)
    print('84 printed wagers accepted by the manager with prerequisites met')


if __name__ == '__main__':
    check()
    check_wagers()
