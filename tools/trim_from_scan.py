# Reads a preset scan (KcSnap KC_PRESET_SCAN output) and updates tools/output_trim.json so every preset
# lands at the same K-weighted loudness as the dry input (target 0 dB), keeping peaks under 0.85.
import re, json, math, os, sys
scan = sys.argv[1]
rows = {}
for l in open(scan):
    m = re.match(r'SCAN\s+(\d+)\s+(.+?)\s+gain\s+([+-][\d.]+) dB\s+peak\s+([\d.]+)', l)
    if m: rows[m[2].strip()] = (float(m[3]), float(m[4]))
src = open('Source/Presets.h').read()
outk = {m[1]: float(m[2]) for m in re.finditer(r'\{ "([^"]+)", \d, \d+, [\d.]+f, [\d.]+f, [\d.]+f, ([\d.]+)f', src)}
def db_of(k): return (k - 5) / 5 * 12 if k >= 5 else -(5 - k) / 5 * 30
def k_of(db): return 5 + db / 12 * 5 if db >= 0 else 5 - (-db) / 30 * 5
trim = json.load(open('tools/output_trim.json')) if os.path.exists('tools/output_trim.json') else {}
n = 0
for name, (g, pk) in rows.items():
    d = 0.0 - g
    if pk * 10 ** (d / 20) > 0.85: d = min(d, 20 * math.log10(0.85 / pk))
    if abs(d) < 0.3: continue
    trim[name] = round(min(9.0, max(1.0, k_of(db_of(outk[name]) + d))), 2); n += 1
json.dump(trim, open('tools/output_trim.json', 'w'), indent=0)
print(n, 'trimmed')
