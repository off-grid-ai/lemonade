# api-check.py <one-core build dir> [vulkan|cuda]: all seven types through the one API, each answer checked.
# Fails (exit 1) on a wrong answer, if the API or an engine's own port answers without the key, or if an engine loaded a core other than the one being tested.
import base64, glob, json, os, re, secrets, shutil, subprocess, sys, time, urllib.request
S = os.environ['OGAI_HOME'] + '/one-core'
core = os.path.realpath(sys.argv[1]); gpu = sys.argv[2] if len(sys.argv) > 2 else 'vulkan'
port = 13515; W = '/work'; bad = []; procs = {}; locks = {}; key = secrets.token_hex(16)
os.makedirs(W + '/config', exist_ok=True); os.makedirs(W + '/cache', exist_ok=True)
cfg = json.load(open(S + ('/lemon/config/config.json' if gpu == 'vulkan' else '/lemon-cuda/config/config.json')))
cfg.update(port=port, websocket_port=port + 1)
for part, exe in (('llamacpp', 'llama'), ('sdcpp', 'sd'), ('whispercpp', 'whisper')):
    for k in cfg[part]:
        if k.endswith('_bin'): cfg[part][k] = f"{core}/{exe}{'-cuda' if gpu == 'cuda' else ''}/{exe}-server"
json.dump(cfg, open(W + '/config/config.json', 'w'), indent=2); shutil.copy(S + '/lemon/config/user_models.json', W + '/config/')
env = {**os.environ, 'LEMONADE_API_KEY': key, 'LLAMA_API_KEY': key, 'GGML_VK_VISIBLE_DEVICES': '0', '__GL_SHADER_DISK_CACHE_SIZE': '4294967296', '__GL_SHADER_DISK_CACHE_PATH': S + '/glcache'}
env.pop("LD_LIBRARY_PATH", None)
srv = subprocess.Popen(['./lemond', '--port', str(port), '--host', '127.0.0.1', '--no-broadcast', '--log-file', 'enabled', W + '/cache', W + '/config'],
                       cwd=os.environ.get('LEMOND_APP', S + '/lemond-app'), env=env, stdout=open(W + '/lemond.log', 'w'), stderr=subprocess.STDOUT)
B = f'http://127.0.0.1:{port}/api/v1'

def call(path, body=None, raw=False):
    q = urllib.request.Request(B + path, None if body is None else json.dumps(body).encode(), {'content-type': 'application/json', 'authorization': 'Bearer ' + key})
    r = urllib.request.urlopen(q, timeout=150).read(); return r if raw else json.loads(r)

def status(url, k): return subprocess.run(['curl', '-s', '-m', '10', '-o', '/dev/null', '-w', '%{http_code}', *(['-H', 'authorization: Bearer ' + k] if k else []), url], capture_output=True, text=True).stdout

def note():  # remember which core every engine of this server has loaded
    kids = []
    for d in filter(str.isdigit, os.listdir('/proc')):
        try: kids += [d] if open(f'/proc/{d}/stat').read().rsplit(')', 1)[1].split()[1] == str(srv.pid) else []
        except OSError: pass
    for p in kids:
        try: exe = os.readlink(f'/proc/{p}/exe'); args = open(f'/proc/{p}/cmdline').read().split('\0'); maps = open(f'/proc/{p}/maps').read()
        except OSError: continue
        if not exe.endswith('-server'): continue
        u = f"http://127.0.0.1:{next((b for a, b in zip(args, args[1:]) if a in ('--port', '--listen-port')), 0)}/props"
        locks.setdefault(exe, set()).add((status(u, ''), status(u, 'nope'), status(u, key)))
        procs[exe] = sorted(set(re.findall(r'/\S*libggml-(?:base|cuda|vulkan)\S*', maps)))

def chat(model, content, n): return call('/chat/completions', {'model': model, 'max_tokens': n, 'temperature': 0, 'messages': [{'role': 'user', 'content': content}], 'chat_template_kwargs': {'enable_thinking': False}})['choices'][0]['message']['content']
def chip(name):  # the API's own word, from the graphs the engine ran, for the model just used
    m = max(call('/health')['all_models_loaded'], key=lambda x: x['last_use']); r = m.get('ran_on') or {}
    ok = r.get('type') == 'gpu' and r.get('device', '').lower().startswith(gpu)
    print(f"api: {name} ran on {r.get('device')} {'ok' if ok else 'FAILED'} {r.get('name')} {r.get('ops')}", flush=True)
    if not ok: bad.append(name + ' chip')
def text(): a = chat('Qwen3.5-9B-Q4_K_M', 'What is the capital of France? One word.', 20); return 'Paris' in a, a
def search():
    v = [call('/embeddings', {'model': 'search-minilm', 'input': t})['data'][0]['embedding'] for t in ('a red bicycle', 'a crimson bike', 'tax return form')]
    cos = lambda a, b: sum(x * y for x, y in zip(a, b)) / (sum(x * x for x in a) * sum(y * y for y in b)) ** .5
    return cos(v[0], v[1]) > cos(v[0], v[2]) + .2, f'{cos(v[0], v[1]):.2f} against {cos(v[0], v[2]):.2f}'
def voice(): a = call('/audio/speech', {'model': 'kokoro-voice', 'input': 'The harbour was quiet before dawn.', 'voice': 'af_heart', 'response_format': 'wav'}, True); open(W + '/voice.wav', 'wb').write(a); return a[:4] == b'RIFF' and len(a) > 60000, f'{len(a)} bytes'
def speech(): t = subprocess.run(['curl', '-s', '-m', '90', '-H', 'authorization: Bearer ' + key, B + '/audio/transcriptions', '-F', 'model=whisper-small-en', '-F', f'file=@{W}/voice.wav'], capture_output=True, text=True).stdout; return bool(re.search(r'harbou?r was quiet before dawn', t, re.I)), t.strip()[:90]
def picture():
    d = call('/images/generations', {'model': 'dreamshaper-xl-turbo', 'prompt': 'a red bicycle leaning on a blue wall, photo', 'size': '1024x1024', 'steps': 6, 'cfg_scale': 2, 'seed': 7, 'response_format': 'b64_json'})
    a = base64.b64decode(d['data'][0]['b64_json']); open(W + '/picture.png', 'wb').write(a); return len(a) > 300000, f'{len(a)} bytes'
def vision():  # reads the picture just made, so it also checks that picture
    img = base64.b64encode(open(W + '/picture.png', 'rb').read()).decode()
    a = chat('qwen3.5-9b-vision', [{'type': 'image_url', 'image_url': {'url': 'data:image/png;base64,' + img}}, {'type': 'text', 'text': 'What object is this and what colour is the wall? One sentence.'}], 50); return bool(re.search('bicycle|bike', a, re.I) and re.search('blue', a, re.I)), a[:90]
def video():
    j = call('/videos', {'model': 'lingbot-video', 'prompt': open(os.environ['OGAI_HOME'] + '/lingbot-rewriter/out/boat.json').read(), 'width': 832, 'height': 480, 'video_frames': 17, 'fps': 24, 'steps': 8, 'cfg_scale': 3, 'flow_shift': 3, 'sampling_method': 'euler', 'seed': 7})
    end = time.time() + 150
    while time.time() < end:
        s = call('/videos/' + j['id'])
        if s['status'] in ('completed', 'failed', 'cancelled'): break
        time.sleep(1)
    if s['status'] != 'completed': return False, json.dumps(s)[:200]
    f = W + '/video.webm'; open(f, 'wb').write(call(f"/videos/{j['id']}/content", raw=True))
    n = subprocess.run(['ffprobe', '-v', 'error', '-count_packets', '-show_entries', 'stream=width,height,nb_read_packets', '-of', 'csv=p=0', f], capture_output=True, text=True).stdout.strip()
    y = subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-i', f, '-vf', 'signalstats,metadata=print:key=lavfi.signalstats.YDIF:file=-', '-f', 'null', '-'], capture_output=True, text=True).stdout
    m = [float(x) for x in re.findall(r'YDIF=([\d.]+)', y)][1:]; m = sum(m) / max(len(m), 1)
    return n.startswith('832,480,17') and .02 < m < 15, f'{n}, frame change {m:.2f}'  # 0 = frozen, high = noise
try:
    subprocess.run(['curl', '-s', '-o', '/dev/null', '--retry', '40', '--retry-delay', '1', '--retry-all-errors', '-f', '-H', 'authorization: Bearer ' + key, B + '/models'])
    for name, f in (('search', search), ('voice', voice), ('speech', speech), ('picture', picture), ('text', text), ('vision', vision), ('video', video)):
        t = time.time()
        try: ok, what = f()
        except Exception as e: ok, what = False, repr(e) + (e.read().decode()[:200] if hasattr(e, 'read') else '')
        note(); print(f"api: {name} {'ok' if ok else 'FAILED'} {time.time() - t:.1f}s {what}", flush=True)
        if not ok: bad.append(name)
        try: chip(name)
        except Exception as e: bad.append(name + ' chip'); print(f'api: {name} ran on FAILED {e!r}', flush=True)
    for exe, libs in procs.items():
        ok = any(f'libggml-{gpu}' in l for l in libs) and all(l.startswith(core + '/') for l in libs)
        print(f"api: {exe.split('/')[-1]} on this core {'ok' if ok else 'FAILED ' + str(libs)}")
        if not ok: bad.append(exe)
    for name, seen in (('the API', {(status(B + '/models', ''), status(B + '/models', 'nope'), status(B + '/models', key))}), *((e.split('/')[-1], v) for e, v in locks.items())):
        ok = all(a == b == '401' and c in ('200', '404') for a, b, c in seen)
        print(f"api: {name} without the key {'refused ok' if ok else 'FAILED ' + str(seen)}")
        if not ok: bad.append('key ' + name)
    if len(procs) < 3: bad.append('engines seen: ' + str(list(procs))); print('api: FAILED only saw', list(procs))
finally:
    srv.terminate()
    try: srv.wait(15)
    except subprocess.TimeoutExpired: srv.kill()
sys.exit(1 if bad else 0)
