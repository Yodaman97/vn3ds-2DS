"""Whole-engine rollback acceptance through real app input and save APIs."""
import os,pathlib,subprocess,tempfile,shutil,wave,math,struct
root=pathlib.Path(__file__).resolve().parents[1]
sanitize=os.environ.get('VN_ROLLBACK_SANITIZE')=='1'
flags='-O1 -g -std=gnu11 -Wl,--wrap=calloc,--wrap=strdup'
if sanitize: flags+=' -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie'
out='build-asan/rollback-test' if sanitize else 'build-host/rollback-test'
sources=' '.join('source/'+p.name for p in (root/'engine/source').glob('*.c'))
subprocess.run(['make','-s','-C','engine','-f','Makefile.host','OUT='+out,
 'CFLAGS='+flags,
 'SRC='+sources+' host/gfx_soft.c host/audio_null.c ../tests/rollback/driver.c'],cwd=root,check=True)
with tempfile.TemporaryDirectory() as t:
 p=pathlib.Path(t)
 shutil.copytree(root/'tests/rollback/game',p/'source')
 with wave.open(str(p/'source/game/tone.wav'),'wb') as w:
  w.setnchannels(1);w.setsampwidth(2);w.setframerate(16000)
  w.writeframes(b''.join(struct.pack('<h',int(2000*math.sin(i*.12))) for i in range(16000)))
 subprocess.run(['tools/vnpack.sh',str(p/'source'),'-o',str(p/'games'),'-q'],cwd=root,check=True)
 game=next((p/'games').glob('*/game.bin')).parent
 subprocess.run([str(root/'engine'/out),str(game),str(p/'root')],check=True)

 policy=game/'rollback.policy'
 original=policy.read_bytes()
 for invalid in (None,b'VN3DS-ROLLBACK-1 00000000 1\n',original.replace(b' 1\n',b' 0\n'),original+b'extra'):
  if invalid is None: policy.unlink()
  else: policy.write_bytes(invalid)
  subprocess.run([str(root/'engine'/out),str(game),str(p/'root'),'unsupported'],check=True)
 for config in ('define config.rollback_enabled = False\n', 'init python:\n    config.rollback_enabled = False\n'):
  (p/'source/game/policy.rpy').write_text(config)
  subprocess.run(['tools/vnpack.sh',str(p/'source'),'-o',str(p/'games'),'-q'],cwd=root,check=True)
  assert policy.read_bytes().endswith(b' 0\n')
  subprocess.run([str(root/'engine'/out),str(game),str(p/'root'),'unsupported'],check=True)
