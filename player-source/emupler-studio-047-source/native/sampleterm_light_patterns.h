/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Patterns from OSCILLUNE SampleTERM v0.2.0, src/pad_lights.h.
 * https://github.com/OSCILLUNE/SampleTERM/tree/v0.2.0
 * Deck transport and indicator ownership live in deck_lights.h. */
#ifndef EMUPLER_SAMPLETERM_LIGHT_PATTERNS_H
#define EMUPLER_SAMPLETERM_LIGHT_PATTERNS_H
enum { PAD_LIGHT_COUNT=16, BUTTON_LIGHT_COUNT=20, FADER_LIGHT_INDEX=16, PAD_LIGHT_MS=80 };
enum pad_light_mode { LIGHT_RAINBOW, LIGHT_PASTEL, LIGHT_COMET, LIGHT_STARS, LIGHT_FIRE, LIGHT_SCROLL, LIGHT_OFF, LIGHT_BRAID, LIGHT_COUNT };
struct pad_rgb { unsigned r,g,b; };

static struct pad_rgb hue_color(unsigned hue,unsigned low,unsigned high) {
    const unsigned step=(hue%128u)*(high-low)/127u;
    const unsigned rising=low+step, falling=high-step;
    switch((hue/128u)%6u) {
    case 0: return (struct pad_rgb){high,rising,low};
    case 1: return (struct pad_rgb){falling,high,low};
    case 2: return (struct pad_rgb){low,high,rising};
    case 3: return (struct pad_rgb){low,falling,high};
    case 4: return (struct pad_rgb){rising,low,high};
    default:return (struct pad_rgb){high,low,falling};
    }
}

enum { SCROLL_LEAD=4, SCROLL_COLUMNS=28, SCROLL_SPAN=37, SCROLL_TICKS=3 };
static unsigned scroll_column(unsigned frame) {
    return (frame/SCROLL_TICKS)%SCROLL_SPAN;
}
static bool scroll_pler(unsigned frame) {
    /* Around the transition, use the lettering at the center of the grid. */
    return scroll_column(frame)+2u>=SCROLL_LEAD+12u;
}
/* Three lit columns plus one separator per letter, 4x4 view, pads 1-4 at bottom. */
static struct pad_rgb pad_scroll_pixel(unsigned frame,unsigned pad) {
    /* EMU in electric blue, PLER in violet. Glyphs are top-to-bottom. */
    static const unsigned char glyphs[][4]={
        {7,6,4,7}, /* E */ {5,7,5,5}, /* M */ {5,5,5,7}, /* U */
        {6,5,6,4}, /* P */ {4,4,4,7}, /* L */
        {7,6,4,7}, /* E */ {6,5,6,5}, /* R */
    };
    const unsigned col=scroll_column(frame)+(pad%4);
    if(col<SCROLL_LEAD || col>=SCROLL_LEAD+SCROLL_COLUMNS)return (struct pad_rgb){0,0,0};
    const unsigned letter=(col-SCROLL_LEAD)/4, x=(col-SCROLL_LEAD)%4, y=3-pad/4;
    if(x>=3 || !(glyphs[letter][y]&(4u>>x)))return (struct pad_rgb){0,0,0};
    return letter<3?(struct pad_rgb){10,53,105}:(struct pad_rgb){79,22,106};
}

static unsigned light_hash(unsigned x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    return x;
}

/* Logical grid follows the real panel: left pairs then right pairs;
 * rows bottom to top, then the four transport/record LEDs. No power/bank status.
 * AC50 protocol: single 0/1/full; bicolour 3*A+B. The physical unit showed
 * a pink blend; the pure white die is not documented, so it is selectable.
 * https://github.com/gospodindilly-ops/mpc-sample-lab/blob/main/docs/control-surface-protocol.en.md#button-leds--cc-on-channel-1
 */
static const struct button_light { unsigned char cc,bicolor; } button_lights[BUTTON_LIGHT_COUNT]={
    {9,1},{11,0},{55,0},{54,0}, /* ERASE, NOTE REPEAT, MINUS, PLUS */
    {49,0},{35,0},{36,1},{53,1}, /* SHIFT, PAD BANK, SAMPLE SELECT, TAP TEMPO */
    {1,1},{0,1},{74,1},{40,1}, /* PAD FX, KNOB FX, LOOP, 16 LEVELS */
    {6,1},{7,1},{75,1},{43,1}, /* SAMPLE, SEQ, CHOP, MUTE */
    {73,0},{80,0},{81,0},{82,0} /* SAMPLE REC, SEQ REC, STOP, PLAY */
};
static const unsigned char comet_path[]={
    0,1,2,3,7,6,5,4,8,9,10,11,15,14,13,12, /* horizontal snake */
    8,4,0,1,5,9,13,14,10,6,2,3,7,11,15, /* vertical snake */
    14,13,12,8,4                         /* return along the edge */
};
enum { COMET_PATH_LEN=sizeof comet_path/sizeof *comet_path, COMET_STEP=3 };
static unsigned comet_path_point(unsigned step,unsigned transpose) {
    const unsigned pad=comet_path[step%COMET_PATH_LEN];
    return transpose?(pad%4u)*4u+pad/4u:pad;
}
static unsigned comet_tail(unsigned frame,unsigned pad,unsigned transpose) {
    const unsigned step=(frame/COMET_STEP)%COMET_PATH_LEN;
    for(unsigned tail=0;tail<4u;tail++)
        if(comet_path_point(step+COMET_PATH_LEN-tail,transpose)==pad)return 4u-tail;
    return 0;
}
/* The two lower keys in each column follow that column's existing trail.
 * No second path, row delay, or change of rule at a turn. */
static unsigned comet_transport_tail(unsigned frame,unsigned key) {
    const unsigned column=2u+key%2u;
    const unsigned step=(frame/COMET_STEP)%COMET_PATH_LEN;
    for(unsigned d=0;d<4u;d++)
        if(comet_path_point(step+COMET_PATH_LEN-d,1)%4u==column)return 4u-d;
    return 0u;
}

static struct pad_rgb pastel_pixel(unsigned frame,unsigned pad) {
    return hue_color(frame*6u+pad*27u,20,55);
}

/* Transport LEDs are fixed red (REC), green (PLAY) and white (STOP).
 * Match the dominant colors of the four nearby pads, not an independent wave. */
static struct pad_rgb pastel_transport_mix(unsigned frame) {
    static const unsigned near[]={2,3,6,7};
    struct pad_rgb sum={0,0,0};
    for(unsigned i=0;i<sizeof near/sizeof *near;i++){
        struct pad_rgb c=pastel_pixel(frame,near[i]);
        sum.r+=c.r;sum.g+=c.g;sum.b+=c.b;
    }
    return sum;
}
static unsigned pastel_transport_level(unsigned frame,unsigned key) {
    const struct pad_rgb c=pastel_transport_mix(frame);
    const unsigned other_red=c.g>c.b?c.g:c.b;
    const unsigned other_green=c.r>c.b?c.r:c.b;
    if(key<2u)return c.r>=other_red+56u?2u:c.r>=other_red+16u?1u:0u;
    if(key==3u)return c.g>=other_green+56u?2u:c.g>=other_green+16u?1u:0u;
    /* White is the neutral/cool accent. Fade out as red or green takes over. */
    const unsigned warm=c.r>c.g?c.r:c.g;
    const unsigned low=c.r<c.g?c.r:c.g;
    const unsigned hi=warm>c.b?warm:c.b;
    const unsigned lo=low<c.b?low:c.b;
    if(hi-lo<=66u || c.b>=warm+34u)return 2u;
    return c.b+28u>=warm?1u:0u;
}
/* BRAID: two opposed diagonal ribbons with unequal phase per row.
 * Fixed-point envelopes make the 48-frame loop continuous. */
static unsigned braid_wave(unsigned phase){
 unsigned t=phase%48;
 return t<12?12-t:t>36?t-36:0;
}
static struct pad_rgb braid_pixel(unsigned frame,unsigned pad){
 unsigned x=pad%4,y=pad/4;
 unsigned a=braid_wave(frame+48-5*x-7*y);
 unsigned b=braid_wave(frame+12+5*x+7*(3-y));
 return (struct pad_rgb){2+6*b,2+5*a+b,4+6*a+2*b};
}
static unsigned button_light_level(unsigned mode,unsigned frame,unsigned key) {
    if(mode==LIGHT_BRAID){
        unsigned a=braid_wave(frame+48-2*key);
        return a>=10?2:a>=6?1:0;
    }
    const unsigned x=key%4u,y=key/4u;
    if(key>=16u) {
        const unsigned k=key-16u;
        if(mode==LIGHT_PASTEL)return pastel_transport_level(frame,k);
        if(mode==LIGHT_COMET) {
            unsigned tail=comet_transport_tail(frame,k);
            return tail>=3u?2u:tail?1u:0u;
        }
        if(mode==LIGHT_STARS) {
            if(k<2u)return 0u; /* no red recording LEDs in Starfield */
            const unsigned p=(frame+k*13u)%53u;
            return p==7u+k?2u:(p>=5u && p<13u+k)?1u:0u;
        }
        if(mode==LIGHT_FIRE) {
            if(k>=2u)return 0u; /* no white STOP or green PLAY in the fire */
            return light_hash((frame/3u)*13u+k*23u+8u)%7u<4u?2u:1u;
        }
        if(mode==LIGHT_SCROLL) {
            /* Alternating double-step and off-beat pulses, never all four on together. */
            static const unsigned masks[]={1,4,0,2,8,2,0,5,0,8,1,0,4,2,8,0};
            const unsigned step=(frame/3u)%16u;
            return masks[step]&(1u<<k)?2u:0u;
        }
        return mode==LIGHT_RAINBOW && k==2u?1u:0u; /* white STOP only */
    }
    if(mode==LIGHT_RAINBOW) {
        if(key!=2u && key!=3u)return 1u;
        /* Long dim shoulders and overlapping handoff, with no fast PWM. */
        const unsigned p=(frame+(key==3u?20u:0u))%40u;
        if(p>=28u)return 0u;
        return p>=11u && p<17u?2u:1u;
    }
    if(mode==LIGHT_PASTEL) {
        unsigned phase=(frame+x*5u+y*3u)%40u;
        unsigned wave=phase<=20u?phase:40u-phase;
        return wave>=16u?2u:wave>=5u?1u:0u;
    }
    if(mode==LIGHT_COMET) {
        unsigned tail=comet_tail(frame,key,1);
        return tail>=3u?2u:tail?1u:0u;
    }
    if(mode==LIGHT_STARS) {
        unsigned t=frame+(key*29u)%49u,phase=t%49u;
        unsigned density=light_hash((t/49u)*31u+key+12u)%4u;
        const unsigned high=9u+density, end=21u+density*2u;
        return phase>=8u && phase<high+5u?2u:phase>=3u && phase<end?1u:0u;
    }
    if(mode==LIGHT_FIRE) {
        unsigned spark=light_hash((frame/3u)*13u+x*11u+91u)%16u;
        if(!y)return 2u;
        if(key==6u)return spark>=10u?2u:0u; /* SAMPLE SELECT flickers */
        if(key==7u)return 1u; /* TAP TEMPO is a steady ember */
        if(y==1u)return spark>=13u?2u:1u;
        if(y==2u)return spark>=9u?1u:0u;
        return (key==13u || key==14u) && spark>=14u?1u:0u;
    }
    if(mode==LIGHT_SCROLL) {
        /* Chase alternating halves and accent the outer edge, no full-panel strobe. */
        const unsigned phase=(frame/2u)%8u;
        const unsigned slot=(x+2u*y)%8u;
        const unsigned d=(phase+8u-slot)%8u;
        return d==0u || (d==4u && (x==0u || x==3u))?2u:(d==1u || d==2u)?1u:0u;
    }
    return 0u;
}
static unsigned button_light_value(unsigned mode,unsigned frame,unsigned key,unsigned white_die) {
    unsigned level=button_light_level(mode,frame,key);
    if(!button_lights[key].bicolor)return level==2u?8u:level;
    unsigned white=white_die==0u?1u:white_die==1u?3u:0u;
    if(mode==LIGHT_PASTEL) {
        unsigned y=key/4u,x=key%4u<2u?0u:3u;
        const struct pad_rgb near=pastel_pixel(frame,y*4u+x);
        /* Cool pad colors use only the white die. Warm shades may mix in red. */
        return level*(near.b>near.r+6u || near.g>near.r+9u?white:4u);
    }
    if(mode==LIGHT_FIRE) {
        const unsigned row=key/4u;
        return level*(row==0u?3u:row<=2u?4u:white);
    }
    if(mode==LIGHT_SCROLL && scroll_pler(frame))
        return level*4u;
    return level*white;
}

/* Subtle blue background. Each star has a short, staggered glow envelope;
 * choose a few new stars every cycle, with no abrupt swap while bright. */
static struct pad_rgb pad_stars(unsigned frame,unsigned pad) {
    const unsigned t=frame+(pad*17u)%53u, phase=t%53u;
    const unsigned seed=light_hash((t/53u)*17u+pad+133u);
    static const unsigned twinkle[]={0,1,2,4,8,14,24,36,49,56,48,38,28,21,15,10,6,3,1,0};
    unsigned glow=(seed%3u!=0 && phase<sizeof twinkle/sizeof *twinkle)?twinkle[phase]:0;
    if(pad<4)glow/=2;
    /* Stable through each twinkle; mostly ice blue with mint and warm gold. */
    if(seed%7u==0)return (struct pad_rgb){glow,glow*3u/4u,2u+glow/8u};
    if(seed%5u==0)return (struct pad_rgb){glow/5u,glow,2u+glow*2u/3u};
    return (struct pad_rgb){glow*3u/4u,glow*7u/8u,2u+glow};
}

/* The hearth stays lit at the bottom. Rising tongues cool from amber
 * to orange to red; the top row only catches occasional embers. */
static struct pad_rgb pad_campfire(unsigned frame,unsigned pad) {
    const unsigned x=pad%4u,y=pad/4u,t=frame/2u;
    const unsigned rise=t>=y?t-y:0u;
    const unsigned spark=light_hash(rise*13u+x*11u+91u)%16u;
    if(y==0)return (struct pad_rgb){50u+spark/2u,25u+spark,3u+spark/4u};
    if(y==1)return (struct pad_rgb){23u+spark*2u,4u+spark,0};
    if(y==2)return spark>5u?(struct pad_rgb){12u+spark*2u,spark/2u,0}:(struct pad_rgb){3,0,0};
    return spark>12u?(struct pad_rgb){4u+spark,spark/5u,0}:(struct pad_rgb){0,0,0};
}

static struct pad_rgb pad_light_pixel(unsigned mode,unsigned frame,unsigned pad) {
    if(mode==LIGHT_BRAID)return braid_pixel(frame,pad);
    if(mode==LIGHT_STARS)return pad_stars(frame,pad);
    if(mode==LIGHT_FIRE)return pad_campfire(frame,pad);
    if(mode==LIGHT_SCROLL)return pad_scroll_pixel(frame,pad);
    if(mode==LIGHT_RAINBOW) return hue_color(frame*9u+pad*48u,1,57);
    if(mode==LIGHT_PASTEL) return pastel_pixel(frame,pad);
    if(mode==LIGHT_COMET) {
        static const unsigned brightness[]={0,10,24,45,63};
        const unsigned tail=comet_tail(frame,pad,0);
        if(tail)return hue_color(frame*11u+pad*17u,2,brightness[tail]);
    }
    return (struct pad_rgb){0,0,0};
}

/* Stock 1.4.0.8 sends individual RGB packets for index 16 in direct
 * response to fader moves. Equal channels produced a white ramp; this
 * firmware trace establishes the address, not the physical color gamut. */
static struct pad_rgb fader_light_pixel(unsigned mode,unsigned frame) {
    struct pad_rgb c={0,0,0};
    switch(mode) {
    case LIGHT_BRAID: c=braid_pixel(frame+5,9);break;
    case LIGHT_RAINBOW: c=hue_color(frame*9u+192u,9,38);break;
    case LIGHT_PASTEL: c=pad_light_pixel(mode,frame,4);break;
    case LIGHT_COMET: c=pad_light_pixel(mode,frame,4);break;
    case LIGHT_STARS: c=pad_stars(frame+11u,8);break;
    case LIGHT_FIRE: c=pad_campfire(frame,4);break;
    case LIGHT_SCROLL:
        if(frame%16u<6u)
            c=scroll_pler(frame)?(struct pad_rgb){65,27,42}:(struct pad_rgb){44,44,44};
        break;
    default:break;
    }
    return c;
}

#endif
