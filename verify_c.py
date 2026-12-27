import json
import subprocess
import sys
from pathlib import Path

answers = sorted(Path('answer').glob('*.json'))
passed = 0
for answer_path in answers:
    name = answer_path.stem
    input_path = Path('test') / f'{name}.yo'
    expected = json.loads(answer_path.read_text(encoding='utf-8'))
    with open('verify_out.json', 'wb') as out:
        result = subprocess.run(
            ['./cpu.exe'],
            stdin=open(input_path, 'rb'),
            stdout=out,
            stderr=subprocess.PIPE,
            timeout=30,
        )
    if result.returncode:
        print(f'[FAIL] {name}: exit {result.returncode}')
        continue
    actual = json.loads(Path('verify_out.json').read_text(encoding='utf-8'))
    if actual == expected:
        print(f'[PASS] {name}')
        passed += 1
    else:
        print(f'[FAIL] {name}: result mismatch')

print('=' * 40)
print(f'Passed: {passed} / {len(answers)}')
if passed == len(answers):
    print('All correct!')
sys.exit(0 if passed == len(answers) else 1)
