"""Inject each NDSP buffer failure into the production audio startup body."""
import pathlib, subprocess, tempfile
root=pathlib.Path(__file__).resolve().parents[1]
src=(root/'engine/source/3ds/audio_3ds.c').read_text()
body=src[src.index('bool audio_init(void)'):src.index('void audio_vox_free(void);')]
stub=r'''
#include <stdbool.h>
#include <stdlib.h>
#include <assert.h>
typedef short s16; typedef int s32;
#define CH_COUNT 3
#define CH_MUSIC 0
#define NBUF 4
#define MOUT 4
#define BUF_BYTES 16
#define MOUT_FRAMES 8
#define R_SUCCEEDED(x) ((x)>=0)
#define NDSP_OUTPUT_STEREO 0
#define NDSP_WBUF_DONE 0
#define NDSP_INTERP_LINEAR 0
#define NDSP_FORMAT_STEREO_PCM16 0
#define RESET_ONESHOT 0
#define CUR_THREAD_HANDLE 0
#define LOG(...) ((void)0)
static struct {s16 *pcm[NBUF];} S[CH_COUNT];
static struct {int status;} mwb[MOUT];
static s16 *mpcm[MOUT];
static bool ndsp_ok,athread_ok,aquit;
static void *athread;
static int aev,mrate,at,fail_at,live; static bool dsp;
static void *linearAlloc(int n){if(at++==fail_at)return NULL;live++;return malloc(n);}
static void linearFree(void*p){assert(p);free(p);live--;}
static int ndspInit(void){if(fail_at==-2)return -1;dsp=true;return 0;}
static void ndspExit(void){assert(dsp);dsp=false;}
static void ndspSetOutputMode(int n){(void)n;}
static void music_init(void){assert(live==(CH_COUNT-1)*NBUF+MOUT);}
static void ndspChnReset(int n){(void)n;}
static void ndspChnSetInterp(int a,int b){(void)a;(void)b;}
#define ndspChnSetFormat ndspChnSetInterp
static int music_rate(void){return 32000;}
static void ndspChnSetRate(int a,float b){(void)a;(void)b;}
static void LightEvent_Init(int*a,int b){(void)a;(void)b;}
static void svcGetThreadPriority(int*a,int b){(void)a;(void)b;}
static void athread_main(void*p){(void)p;}
static void *threadCreate(void(*fn)(void*),void*p,int stack,int prio,int core,bool detached){(void)fn;(void)p;(void)stack;(void)prio;(void)core;(void)detached;return NULL;}
'''
main=r'''
int main(int argc,char**argv){assert(argc==2);fail_at=atoi(argv[1]);bool ok=audio_init();
if(ok){assert(dsp&&ndsp_ok&&!athread_ok);for(int ch=0;ch<CH_COUNT;ch++)for(int i=0;i<NBUF;i++)if(S[ch].pcm[i])linearFree(S[ch].pcm[i]);for(int i=0;i<MOUT;i++)linearFree(mpcm[i]);ndspExit();}
else assert(!ndsp_ok);assert(!live&&!dsp);return 0;}
'''
with tempfile.TemporaryDirectory() as t:
 p=pathlib.Path(t);(p/'test.c').write_text(stub+body+main)
 subprocess.run(['cc','-std=c11','-Wall','-Werror','-Wno-misleading-indentation',str(p/'test.c'),'-o',str(p/'test')],check=True)
 for i in range(-2,12): subprocess.run([str(p/'test'),str(i)],check=True)
print('PASS: NDSP failure and all audio allocation failures clean up; thread failure retains main-loop fallback')
