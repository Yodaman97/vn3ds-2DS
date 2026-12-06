"""Whole-engine rollback acceptance through real app input and save APIs."""
import os,pathlib,subprocess,tempfile
root=pathlib.Path(__file__).resolve().parents[1]
sources=' '.join('source/'+p.name for p in (root/'engine/source').glob('*.c'))
subprocess.run(['make','-s','-C','engine','-f','Makefile.host','OUT=build-host/rollback-test',
 'CFLAGS=-O1 -g -std=gnu11 -Wl,--wrap=calloc,--wrap=strdup',
 'SRC='+sources+' host/gfx_soft.c host/audio_null.c ../tests/rollback/driver.c'],cwd=root,check=True)
with tempfile.TemporaryDirectory() as t:
 p=pathlib.Path(t)
 subprocess.run(['tools/vnpack.sh','tests/rollback/game','-o',str(p/'games'),'--no-audio','-q'],cwd=root,check=True)
 game=next((p/'games').glob('*/game.bin')).parent
 subprocess.run([str(root/'engine/build-host/rollback-test'),str(game),str(p/'root')],check=True)
