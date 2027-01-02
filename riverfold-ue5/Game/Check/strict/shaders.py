#!/usr/bin/env python3
"""shaders.py [COMMANDLET.cpp]: gives the text of each material in RvMakeAssetsCommandlet.cpp to a real shader compiler, the way Unreal wraps it in a function.
Unreal only tells about a mistake there while the materials are made, and then the ground is grey. Needs glslangValidator (Ubuntu: glslang-tools); without it nothing is checked.
It also says when one text is longer than the Windows compiler takes: 16380 bytes for one literal, so 8190 wide characters (error C2026, before MSVC 14.51)."""
import os, re, shutil, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__)); folder = os.path.join(here, '../../Source/RiverfoldEditor/')
S = open(sys.argv[1] if len(sys.argv) > 1 else folder + 'RvMakeAssetsCommandlet.cpp', encoding='utf8').read(); bad = 0
def skip(i):
	"""The place after the text, sign or note that starts at i."""
	if S.startswith('R"(', i): return S.index(')"', i) + 2
	if S.startswith('/*', i): return S.index('*/', i) + 2
	if S.startswith('//', i): return S.index('\n', i)
	if S[i] in '"\'':
		j = i + 1
		while S[j] != S[i]: j += 2 if S[j] == '\\' else 1
		return j + 1
	return i + 1
def parts(i):
	"""What stands between the brackets that open at i, cut at the commas."""
	out, depth, start = [], 0, i + 1
	while True:
		if S[i] in '([{': depth += 1
		elif S[i] in ')]}':
			depth -= 1
			if depth == 0: out.append((start, S[start:i].strip())); return out
		elif S[i] == ',' and depth == 1: out.append((start, S[start:i].strip())); start = i + 1
		i = skip(i)
def literal(t): return ''.join(a if a else b.encode().decode('unicode_escape') for a, b in re.findall(r'R"\((.*?)\)"|"((?:[^"\\]|\\.)*)"', t, re.S))
def line(i): return S.count('\n', 0, i) + 1
i = 0
while i < len(S):
	j = skip(i)
	if S.startswith('R"(', i) and j - i - 5 > 8000: bad += 1; print('RvMakeAssetsCommandlet.cpp:%d: error: a text of %d characters; cut it in two with )") TEXT(R"(' % (line(i), j - i - 5))
	i = j
TYPES = {'WP': 'FWSVector3', 'Cam': 'FWSVector3', 'P': 'FWSVector3', 'A': 'float', 'Mouse': 'float4', 'Kind': 'float', 'Rest': 'float3', 'Inward': 'float3', 'Motion': 'float3', 'BonesA': 'float2', 'BonesB': 'float2', 'BonesC': 'float2'}
def kind(name, value, text):
	"""What Unreal passes for this input."""
	if name == 'VC': return 'float3' if 'VertexColor>' in value else 'float4' # Joined with the alpha.
	if 'K.Glass' in value: return 'float4'
	if name == 'P' and value == 'In': return 'float3'
	if name in ('UV', 'UV0', 'UV1', 'UV2'): return 'float2'
	if name in ('N', 'C', 'RGB', 'Tint', 'Cover', 'River'): return 'float4' if 'PPI_' in value else 'float3'
	if name == 'Base': return 'float4'
	return TYPES.get(name, 'float')
def pairs(t): return re.findall(r'\{\s*"(\w+)",\s*((?:[^{}]|\{[^{}]*\})*?)\}(?=\s*[,}])', t)
helpers = literal(S[S.index('Helpers = TEXT('):S.index('/** What the weather')])
work = []
grounds = [(p[0], literal(q[1])) for m in re.finditer(r'\n\tGround\(', S) for p, q in [parts(m.end() - 1)]]
for m in re.finditer(r'(?<!\* )\bCode\(', S):
	a = parts(m.end() - 1)
	if 'const TCHAR*' in a[0][1]: continue
	inputs, outputs, size = pairs(a[2][1]), pairs(a[3][1]) if len(a) > 3 else [], a[1][1]
	if a[0][1] == 'Text': work += [(at, t, size, inputs, outputs) for at, t in grounds]
	elif re.match(r'\w+\s*\?', a[0][1]):
		texts = re.split(r'(?<=\))\s*:\s*(?=TEXT\()', a[0][1]); assert len(texts) == 2; work += [(a[0][0], literal(t), size, inputs, outputs) for t in texts]
	else: work.append((a[0][0], literal(a[0][1]), size, inputs, outputs))
tool = shutil.which('glslangValidator')
if not tool: print('materials: not checked, there is no glslangValidator here'); sys.exit(bad > 0)
SIZE = {'CMOT_Float1': 'float', 'CMOT_Float2': 'float2', 'CMOT_Float3': 'float3', 'CMOT_Float4': 'float4'}
with tempfile.TemporaryDirectory() as tmp:
	for n, (at, text, size, inputs, outputs) in enumerate(work):
		args = ['%s %s' % (kind(k, v, text), k) if k != 'Map' else 'Texture2D Map, SamplerState MapSampler' for k, v in inputs] + ['inout %s %s' % (SIZE[v], k) for k, v in outputs]
		before = 'struct FWSVector3 { float3 Tile, Offset; }; float3 WSDemote(FWSVector3 v) { return v.Tile * 2097152.0 + v.Offset; }\nstruct RvView { float GameTime; uint StateFrameIndexMod8; }; uniform RvView View; struct RvPixel { float4 SvPosition; }; static RvPixel Parameters; float InterleavedGradientNoise(float2 p, float f) { return frac(dot(p, float2(0.06, 0.005)) + f); }\n#define Texture2DSampleLevel(T, S, UV, L) T.SampleLevel(S, UV, L)\n#line 1\n' + helpers + '\n#line 1\n%s Custom(%s)\n{\n#line %d\n' % (SIZE[size], ', '.join(args), line(at))
		call, declare = [], ''
		for k, v in inputs:
			t = kind(k, v, text)
			if k == 'Map': declare += 'Texture2D inMap : register(t0); SamplerState inMapSampler : register(s0);\n'; call += ['inMap', 'inMapSampler']
			else: declare += 'uniform %s in%s;\n' % (t, k) if t != 'FWSVector3' else 'uniform float3 in%sT, in%sO;\n' % (k, k); call.append('in' + k if t != 'FWSVector3' else k)
		body = ''.join('FWSVector3 %s; %s.Tile = in%sT; %s.Offset = in%sO; ' % (k, k, k, k, k) for k, v in inputs if kind(k, v, text) == 'FWSVector3') + ''.join('%s o%s = (%s)0; ' % (SIZE[v], k, SIZE[v]) for k, v in outputs)
		body += '%s r = Custom(%s); ' % (SIZE[size], ', '.join(call + ['o' + k for k, _ in outputs])); body += 'float sum = dot(r, r)' + ''.join(' + dot(o%s, o%s)' % (k, k) for k, _ in outputs) + '; return sum.xxxx;'
		path = os.path.join(tmp, '%d.hlsl' % n)
		open(path, 'w').write(before + text + '\n}\n#line 1\n' + declare + 'float4 main() : SV_Target { ' + body + ' }\n')
		r = subprocess.run([tool, '-D', '-V', '--auto-map-bindings', '--auto-map-locations', '-S', 'frag', '-e', 'main', '-o', path + '.spv', path], capture_output=True, text=True)
		if r.returncode: bad += 1; print('RvMakeAssetsCommandlet.cpp:%d: error in a material:' % line(at)); print('\n'.join('  ' + l.replace(path, '') for l in r.stdout.splitlines() if 'ERROR' in l)[:600])
print('materials: %d texts, %d errors' % (len(work), bad)); sys.exit(bad > 0)
