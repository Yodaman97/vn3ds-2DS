"""ASan/UBSan fault injection into the actual game loader and script VM."""
import os, pathlib, subprocess, tempfile
root=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as t:
    t=pathlib.Path(t)
    subprocess.run(['tools/vnpack.sh','tests/stability/game','-o',str(t/'converted'),'--no-audio','-q'],cwd=root,check=True)
    base=['cc','-std=gnu11','-g','-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer','-Iengine/source']
    for source in ['game','vm']:
        subprocess.run(base+['-Dmalloc=test_malloc','-Dcalloc=test_calloc','-Dstrdup=test_strdup','-c',f'engine/source/{source}.c','-o',str(t/f'{source}.o')],cwd=root,check=True)
    subprocess.run(base+['tests/stability/alloc_driver.c',str(t/'game.o'),str(t/'vm.o'),'-lm','-o',str(t/'test')],cwd=root,check=True)
    game=next((t/'converted').glob('*/game.bin')).parent
    env=dict(os.environ,ASAN_OPTIONS='detect_leaks='+os.environ.get('VN_LSAN','1')+':halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
    subprocess.run([str(t/'test'),str(game)],cwd=root,env=env,check=True,timeout=120)
