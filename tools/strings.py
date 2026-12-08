# The string table's tool (src/lang.h): lists every string the player reads, from the source, into
# lang/template.txt, and brings each language file in lang/ up to date with it (new strings added with an empty
# translation, translations kept, strings the game no longer uses moved to the end under "# no longer used").
# Also writes lang/xx.txt, a test language (accented, a third longer, in brackets) to find text that isn't in the
# table yet and text that doesn't fit; dev builds have it built in.
# Strings are found in TR("..."), TRF("...", ...), TRN("...") and in say("...") and notice("...") (messages are looked
# up whole when they are shown). Run: python tools/strings.py
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC, LANG = os.path.join(ROOT, 'src'), os.path.join(ROOT, 'lang')

CALL = re.compile(r'\b(TR|TRF|TRN|say|notice)\s*\(')
LIT = re.compile(r'\s*"((?:[^"\\\n]|\\.)*)"')

def unc(s):  # a C literal's text
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            n = s[i + 1]
            if n == 'x':
                m = re.match(r'[0-9a-fA-F]{1,2}', s[i + 2:])
                out.append(chr(int(m.group(0), 16))); i += 2 + len(m.group(0)); continue
            out.append({'n': '\n', 't': '\t', '"': '"', '\\': '\\', "'": "'", '0': '\0'}.get(n, n)); i += 2; continue
        out.append(c); i += 1
    return ''.join(out)

def esc(s):  # for a language file
    o = []
    for ch in s:
        if ch == '\\': o.append('\\\\')
        elif ch == '\n': o.append('\\n')
        elif ch == '\t': o.append('\\t')
        elif ord(ch) < 32 or ord(ch) == 127: o.append('\\x%02x' % ord(ch))
        else: o.append(ch)
    return ''.join(o)

def strip_comments(text):  # blank out comments, keep strings and line numbers
    out, i, n = [], 0, len(text)
    while i < n:
        if text.startswith('//', i):
            j = text.find('\n', i); j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2); j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:j])); i = j
        elif text[i] == '"':
            m = re.compile(r'"(?:[^"\\\n]|\\.)*"').match(text, i)
            j = m.end() if m else i + 1
            out.append(text[i:j]); i = j
        elif text[i] == "'":
            m = re.compile(r"'(?:[^'\\\n]|\\.)*'").match(text, i)
            j = m.end() if m else i + 1
            out.append(text[i:j]); i = j
        else:
            out.append(text[i]); i += 1
    return ''.join(out)

def scan():
    found = {}  # english -> [where]
    order = []
    for fn in sorted(os.listdir(SRC)):
        if not fn.endswith(('.cpp', '.h')) or fn.endswith('_data.h'): continue
        text = strip_comments(open(os.path.join(SRC, fn), encoding='utf-8', errors='replace').read())
        for m in CALL.finditer(text):
            if fn == 'lang.h' or (fn == 'lang.cpp'): continue
            pos, parts = m.end(), []
            while True:
                lm = LIT.match(text, pos)
                if not lm: break
                parts.append(unc(lm.group(1))); pos = lm.end()
            if not parts: continue
            rest = text[pos:pos + 3].lstrip()
            if m.group(1) in ('say', 'notice') and not (rest.startswith(',') or rest.startswith(')')): continue  # (a literal joined to more text)
            s = ''.join(parts)
            if not s.strip() or not re.search(r'[A-Za-z]', s): continue
            line = text.count('\n', 0, m.start()) + 1
            if s not in found: found[s] = []; order.append(s)
            found[s].append('%s:%d' % (fn, line))
    return order, found

def read_lang(path):
    head, tr, cur = [], {}, None
    for raw in open(path, encoding='utf-8-sig').read().split('\n'):
        if raw.startswith('en:'): cur = raw[4:] if len(raw) > 3 else ''
        elif raw.startswith('tr:') and cur is not None: tr[cur] = raw[4:] if len(raw) > 3 else ''; cur = None
        elif raw.startswith('@'): head.append(raw)
    return head, tr

def write_lang(path, head, order, found, tr, note):
    out = list(head) + ['', '# ' + note, '# Each string: "en:" the English (leave it as it is), "tr:" the translation (empty: shown in English).',
                        '# Keep %d, %s, %.1f and the like, in the same order; \\n is a line break.', '']
    last = None
    for s in order:
        f = found[s][0].split(':')[0]
        if f != last: out += ['# ---- %s' % f, '']; last = f
        out += ['en: ' + esc(s), 'tr: ' + tr.get(esc(s), ''), '']
    old = [k for k in tr if k not in set(esc(s) for s in order) and tr[k]]
    if old:
        out += ['# ---- no longer used (kept in case the English comes back)', '']
        for k in old: out += ['en: ' + k, 'tr: ' + tr[k], '']
    open(path, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
    return sum(1 for s in order if tr.get(esc(s)))

ACC = dict(zip('aeiouyAEIOUYcnsrzCNSRZ', 'áêïõüÿÅÉÎÕÜÝçñšřžÇÑŠŘŽ'))
def pseudo(s):
    out, i = [], 0
    while i < len(s):  # keep printf conversions and escapes as they are
        m = re.match(r'%[-+ #0-9.*]*[hlLqjzt]*[a-zA-Z%]', s[i:])
        if m: out.append(m.group(0)); i += len(m.group(0)); continue
        out.append(ACC.get(s[i], s[i])); i += 1
    t = ''.join(out)
    pad = '~' * max(1, len(s) // 3)
    return '[' + t + pad + ']'

def main():
    order, found = scan()
    os.makedirs(LANG, exist_ok=True)
    tpl = os.path.join(LANG, 'template.txt')
    write_lang(tpl, ['@language (the language\'s name, in itself)'], order, found, {},
               'Template for a new language: copy to <code>.txt (de.txt, fr.txt, pt-br.txt...) and fill in the tr: lines.')
    # the test language
    write_lang(os.path.join(LANG, 'xx.txt'), ['@language Test [áccénts ~~~]'], order, found, {esc(s): esc(pseudo(s)) for s in order},
               'The test language: made by tools/strings.py, not by hand.')
    for fn in sorted(os.listdir(LANG)):
        if not fn.endswith('.txt') or fn in ('template.txt', 'xx.txt'): continue
        p = os.path.join(LANG, fn)
        head, tr = read_lang(p)
        done = write_lang(p, head, order, found, tr, 'Translation of Bryce. Brought up to date by tools/strings.py.')
        print('%s: %d of %d translated' % (fn, done, len(order)))
    print('%d strings in lang/template.txt' % len(order))

if __name__ == '__main__':
    main()
