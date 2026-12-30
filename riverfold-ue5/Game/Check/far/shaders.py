"""Takes the sums of the ground out of RvMakeAssetsCommandlet.cpp and writes them as C++, so that a program can draw with them. shaders.py COMMANDLET.cpp OUT.inc"""
import re, sys
S = open(sys.argv[1], encoding='utf8').read()
S = S.replace(')") TEXT(R"(', '') # A long text in two parts, for the compiler of Windows.
def raw(start):
    i = S.index(start); a = S.index('TEXT(R"(', i) + 8; return S[a:S.index(')")', a)]
def cpp(t):
    t = t.replace('[branch] ', '') # The processor does that anyway.
    t = re.sub(r'(?<![\w.])(\d+\.\d*(?:e-?\d+)?|\d+e-?\d+)(?![\w.])', r'\1f', t)
    return t
out = ['/* Made by shaders.py. */', cpp(raw('* Helpers =')).replace('float3 RvD(FWSVector3 v) { return WSDemote(v); }', '')]
m = re.search(r'TEXT\("(float2 P = RvD\(WP\)[^"]*float old[^"]*)"\)', S)
out.append('static float SnowHere(float3 WP) {' + cpp(m.group(1)) + '}')
ARGS = 'float3 WP, float3 Cam, float4 VC, float3 N, float2 UV0, float2 UV1, float2 UV2, float Wet, float White, float World, float Grass, float3 &Bump, float &Rough, float &Metal, float &Spec, float &Op'
def add(name, text, before=''): out.append('static float3 %s(%s) { %s\n%s\n}' % (name, ARGS, before, cpp(text)))
add('Land', raw('K(TEXT("M_Land"))'))
add('River', raw('M_River'), 'static const float FarSea = std::getenv("FARSEA") ? std::atof(std::getenv("FARSEA")) : 1;')
add('Shore', raw('K(TEXT("M_Shore"))'), 'float2 UV = UV0;')
for n in ('Road', 'Shoulder', 'Pavement', 'Ballast'): add(n, raw('Ground(TEXT("M_%s")' % n), 'float2 UV = UV0; const float Id = VC.w;')
i = S.index('Ground(TEXT("M_Rail")'); a = S.index('TEXT("float', i) + 6; add('Rail', S[a:S.index('"));', a)], 'float2 UV = UV0;')
add('Field', raw('K(TEXT("M_Field"))'), 'float2 UV = UV0; float3 RGB = VC.xyz;')
add('Verge', raw('K(TEXT("M_Verge"))').replace('Mask', 'Op'), 'float2 UV = UV0; float3 RGB = VC.xyz;')
add('Ditch', raw('K(TEXT("M_Ditch"))').replace('Mask', 'Op'), 'float2 UV = UV0;')
open(sys.argv[2], 'w').write('\n'.join(out).replace('float RvHash(float2 p) {', 'float RvHash(float2 p) { Hashes++;') + '\n')
