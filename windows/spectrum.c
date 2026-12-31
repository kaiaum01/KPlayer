/* Read a short window of the current local track. No recording device is opened. */
#define MA_NO_DEVICE_IO
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_ENCODING
#define MA_NO_THREADING
#define MINIAUDIO_IMPLEMENTATION
#include "../source/vendor/miniaudio.h"

static ma_decoder decoder;
static int ready;
static char last[1024];

void spectrum_close(void) {
    if (ready) ma_decoder_uninit(&decoder);
    ready=0;
    last[0]=0;
}

int spectrum_read(const char *file, long long ms, float *levels) {
    if (!file || !*file || ms<0) return 0;
    if (strcmp(file,last)) {
        spectrum_close();
        if (strlen(file)>=sizeof last) return 0;
        strcpy(last,file);
        ma_decoder_config config=ma_decoder_config_init(ma_format_f32,1,44100);
        ready=ma_decoder_init_file(file,&config,&decoder)==MA_SUCCESS;
    }
    if (!ready) return 0;
    float pcm[2048]={0};
    ma_uint64 got=0;
    if (ma_decoder_seek_to_pcm_frame(&decoder,(ma_uint64)ms*441/10)!=MA_SUCCESS) return 0;
    ma_decoder_read_pcm_frames(&decoder,pcm,2048,&got);
    if (!got) return 0;
    for (int i=0;i<2048;i++) pcm[i]*=.5f-.5f*cosf(i*6.2831853f/2047);
    /* Log-spaced Goertzel bins from 45 Hz to 16 kHz. */
    for (int b=0;b<32;b++) {
        double coef=2*cos(6.283185307*45*pow(16000.0/45,b/31.0)/44100.0);
        double a=0,c=0;
        for (int i=0;i<2048;i++) {
            double q=pcm[i]+coef*a-c;
            c=a;a=q;
        }
        double power=fmax(1e-14,(a*a+c*c-coef*a*c)/(512.*512.));
        levels[b]=(float)fmin(1.,fmax(0.,(10.*log10(power)+72.)/72.));
    }
    return 1;
}
