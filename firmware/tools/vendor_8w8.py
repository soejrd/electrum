#!/usr/bin/env python3
"""Import the 8W8 voice circuits into vendor-src/8w8 as single-precision code.

Usage: vendor_8w8.py <8W8 checkout>   (pinned revision: see vendor-src/8w8/README.md)

Mechanical edit only, so it can be re-run on a newer upstream: in code (not in
comments or strings) `double` becomes `float`, unsuffixed floating literals get
an `f` suffix and libm calls use their float versions. tanhf calls go to w8_tanhf
(w8_fastmath.h, kept beside the import). A modification notice is
added under each file's copyright line (GPL-3.0 section 7(c), see NOTICE)."""
import pathlib, re, shutil, sys

FILES = ['w8_dsp.h', 'w8_circuit_common.h', 'w8_shape.h', 'w8_bd_circuit.h', 'w8_sd_circuit.h',
         'w8_tom_circuit.h', 'w8_cp_circuit.h', 'w8_mt_circuit.h', 'w8_rs_circuit.h', 'w8_rim.h']
MATH = r'exp|exp2|pow|tanh|sinh|cosh|sin|cos|tan|asin|acos|atan|atan2|log|log2|log10|sqrt|fabs|floor|ceil|fmod|round|fmin|fmax'
LITERAL = re.compile(r'(?<![\w.])((?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?|\d+[eE][-+]?\d+)(?![\w.])')
CALL = re.compile(r'(?<![\w.:>])(' + MATH + r')\s*\(')
NOTICE = ('/* Modified for md-controller by tools/vendor_8w8.py: converted to single precision\n'
          ' * (double -> float, float literals and libm calls; tanh from w8_fastmath.h).\n'
          ' * Not the original 8W8. */\n')

def convert_code(code):
    code = re.sub(r'\bdouble\b', 'float', code)
    code = LITERAL.sub(lambda m: m.group(1) + 'f', code)
    code = CALL.sub(lambda m: m.group(1) + 'f(', code)
    return re.sub(r'\btanhf\(', 'w8_tanhf(', code)

def convert(text):
    out, i, n = [], 0, len(text)
    code_start = 0
    while i < n:
        if text.startswith('//', i) or text.startswith('/*', i) or text[i] in '"\'':
            out.append(convert_code(text[code_start:i]))
            if text.startswith('//', i): j = text.find('\n', i); j = n if j < 0 else j
            elif text.startswith('/*', i): j = text.index('*/', i) + 2
            else:
                q = text[i]; j = i + 1
                while text[j] != q: j += 2 if text[j] == '\\' else 1
                j += 1
            out.append(text[i:j]); i = code_start = j
        else: i += 1
    out.append(convert_code(text[code_start:]))
    return ''.join(out)

def main():
    src = pathlib.Path(sys.argv[1])
    dst = pathlib.Path(__file__).resolve().parents[1] / 'vendor-src/8w8'
    dst.mkdir(exist_ok=True)
    for name in FILES:
        text = convert((src / 'src/dsp' / name).read_text())
        first = text.index('\n') + 1          # keep the copyright line first
        if 'w8_tanhf(' in text:                # after the include guard
            guard = re.search(r'#define W8_\w+_H\n', text)
            text = text[:guard.end()] + '#include "w8_fastmath.h"\n' + text[guard.end():]
        (dst / name).write_text(text[:first] + NOTICE + text[first:])
    for name in ['LICENSE', 'NOTICE']: shutil.copyfile(src / name, dst / name)

if __name__ == '__main__': main()
