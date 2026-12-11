"""Check printf compatibility for literal bilingual UI strings."""
import ast
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
literal = r'"(?:\\.|[^"\\])*"'
pairs = re.compile(r'controllerUiText\(\s*(' + literal + r')\s*,\s*(' + literal + r')\s*\)')
conversion = re.compile(r'%(?:[-+ #0]*\d*(?:\.\d+)?(?:hh|ll|[hljztL])?)[diuoxXfFeEgGaAcspn%]')
count = 0
for path in sorted((root / 'src').glob('*.cc')):
    for english, russian in pairs.findall(path.read_text(encoding='utf-8')):
        english, russian = ast.literal_eval(english), ast.literal_eval(russian)
        assert conversion.findall(english) == conversion.findall(russian), (path, english, russian)
        assert all(ord(char) < 128 for char in english), (path, english)
        russian.encode('latin1').decode('cp1251')
        count += 1
assert count >= 45, count
print(f'Bilingual UI: {count} literal pairs, matching printf arguments and CP1251 encoding')
