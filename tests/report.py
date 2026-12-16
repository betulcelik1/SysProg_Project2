"""Render E1 observations from the current run using the Python standard library."""
import csv
from html import escape
from pathlib import Path

with open('e1.csv', encoding='utf8') as stream:
    rows = list(csv.DictReader(stream))
passed = sum(row['check'] == 'PASS' for row in rows)
ok = len(rows) == passed == 6
verdict = ('All six runs matched H4. In A both streams reached out.txt. In B only OUT reached '
           'out.txt and ERR followed the original stdout. The file size fell from 8 to 4 bytes.'
           if ok else 'The observations do not fully confirm H4. Check missing output, process '
           'status and descriptor order in each failed run before drawing a conclusion.')
body = ''
bars = ''
for row in rows:
    key = row['scenario'] + row['run']
    raw = Path(key, 'out.txt')
    contents = raw.read_bytes().decode(errors='replace').replace('\n', ' ↵ ') if raw.exists() else 'missing'
    fields = [key, row['stdout_target'], row['stderr_target'], contents, row['file_bytes'], row['check']]
    body += '<tr>' + ''.join('<td>' + escape(v) + '</td>' for v in fields) + '</tr>'
    size = int(row['file_bytes'])
    bars += f'<div>{key} <i style="width:{max(0,size)*5}%"></i> {size} B</div>'
env = escape('\n'.join(Path('environment.txt').read_text().splitlines()[:6]))
page = f"""<!doctype html><html lang="en"><meta charset="utf-8"><title>E1 • Mini-shell</title>
<style>@page{{size:A4;margin:13mm}} body{{max-width:780px;margin:auto;color:#152c45;font:13px/1.3 Arial,sans-serif}}
h1{{font-size:25px}} h2{{margin-top:10px;font-size:16px;color:#006861;margin-bottom:3px}} p{{margin:4px 0 9px}}
table{{width:100%;border-collapse:collapse;font-size:13px}} td,th{{padding:4px;border-bottom:1px solid #adbfca;text-align:left}}
i{{display:inline-block;border-top:9px solid #00877a;margin:0 9px}}pre{{font-size:11px;white-space:pre-wrap}}
</style><h1>Mini-shell and redirection order</h1>
<p>System Programming · Student 1 · Experiment E1</p>
<h2>Objective and design</h2>
<p>RQ1 asks how redirection order affects the destinations of standard output and error.
H4 predicts different destinations when the same two operators are reversed.
The parser separates arguments from ordered redirections. After fork(), the child applies open()
and dup2() before execvp(). The parent waits with waitpid() and retains its descriptors.
Temporary descriptors are closed unless open() already returned the requested descriptor.</p>
<h2>Method</h2>
<p>A runs <code>./probe &gt; out.txt 2&gt;&amp;1</code>. B runs <code>./probe 2&gt;&amp;1 &gt; out.txt</code>.
Only operator order changes. Each run uses a fresh directory, the same machine, binaries and file system.
The probe writes OUT and then ERR, each followed by a newline. Separate files capture the original
stdout and stderr. Three repetitions per order check byte content, exit status and both captures.</p>
<h2>Table 1. Observed destinations and file contents</h2>
<table><tr><th>Run</th><th>stdout</th><th>stderr</th><th>out.txt (↵ newline)</th><th>Bytes</th><th>Check</th></tr>{body}</table>
<p>Table 1 records {passed} successful checks out of {len(rows)}. The original_stdout capture represents
what an interactive user would see on the terminal.</p>
<h2>Figure 1. Bytes written to out.txt per run</h2>{bars}
<p>Each four-byte increment in Figure 1 corresponds to one complete probe line. A value of −1 flags a missing file.</p>
<h2>Discussion and conclusion</h2><p>{verdict} The duplication copies the current target of descriptor 1.
Reassigning descriptor 1 later leaves descriptor 2 unchanged. This test covers sequential writes from one process.
Concurrent writers or buffered output could change line order. The experiment measures routing, not speed.</p>
<h2>Run environment</h2><pre>{env}</pre></html>"""
Path('Student1_Report.html').write_text(page, encoding='utf8')
print(verdict)
raise SystemExit(0 if ok else 1)
