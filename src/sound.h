// SID playback in the lower border. Each track drives one voice. All working
// variables live outside Oscar64's zero page because the IRQ can interrupt C
// code.

#ifndef RFK_SOUND_H
#define RFK_SOUND_H

#define MUS_TITLE 0
#define MUS_BONUS 1
#define MUS_OVER 2
#define MUS_INTRO 3

void sound_init(void);
void sound_game(char on);
void music_play(char id);
void music_stop(void);
void sound_bass_toggle(void);
char music_playing(void);
#ifdef WITH_PSID
void psid_install(void);
void psid_stop(void);
#endif

extern volatile char snd_fmask;

extern volatile char vsnd[5];
extern volatile char sfx_req;
extern char bar, gspeed;

#include "music/music_ids.h"
#include "music/music_decl.h"

#define REQ_MUSIC 1
#define REQ_STOP 2
#define REQ_GAME 3
#define REQ_GAMEOFF 4
#ifdef WITH_PSID
#define REQ_PSID 5
#endif

extern volatile char t_act[3];
extern volatile char t_lo[3];
extern volatile char t_hi[3];
extern volatile char t_llo[3];
extern volatile char t_lhi[3];
extern volatile char t_ldi[3];
extern volatile char t_ins[3];
extern volatile char t_cd[3];
extern volatile char t_goff[3];
extern volatile char t_note[3];
extern volatile char t_arp[3];
extern volatile char t_mode[3];
extern volatile char t_age[3];
extern volatile char t_flo[3];
extern volatile char t_fhi[3];
extern volatile char t_pw[3];
extern volatile char t_pws[3];
extern volatile char t_sw[3];
extern volatile char t_vd[3];
extern volatile char t_vph[3];
extern volatile char t_q[3];
extern volatile char t_gate[3];
extern volatile char t_rowlen[3];
extern volatile char t_dyn[3];
extern volatile char t_song[3];

extern volatile char s_mode;
extern volatile char s_req;
extern volatile char s_arg;
extern volatile char cur_song;
extern volatile char f_base;
extern volatile char f_env;
extern volatile char f_dec;
extern volatile char f_route;
extern volatile char f_res;
extern volatile char f_ph;
extern volatile char f_div;
extern volatile char snd_bass_on;
#ifdef WITH_PSID
extern volatile char psid_on;
extern char psid_tramp[7];
#endif
extern volatile char sfx_prio;
extern volatile char stepflip;
extern volatile char sir_pw[2];
extern volatile char sir_pws[2];
extern volatile char tmpa, tmpb, tmpc, tmpd, tmpe, tmpf, tmpg, tmpi, tmpj;

extern const char vo[3];
extern const char sirvo[2];
extern const char bitm[3];
extern const char vib_mag[8];
extern const char sfx_prio_tab[8];

#pragma optimize(push)
#pragma optimize(noasm)

// Process a pending mode change first. Otherwise update the active voices and
// finish with the filter registers.
__asm sound_frame
{
		lda s_req
		beq .norq
		jsr .request
		rts
.norq:	lda s_mode
		bne .run
		rts
.run:	cmp #2
		beq .gamepre
#ifdef WITH_PSID
		lda psid_on
		beq .nopsid
		jmp psid_tramp
.nopsid:
#endif
		jsr .musicpre
		jmp .tracks
.gamepre:
		jsr .gamepre2
.tracks:
		lda t_act
		beq .t1
		ldx #0
		jsr .trk
.t1:	lda t_act+1
		beq .t2
		ldx #1
		jsr .trk
.t2:	lda t_act+2
		beq .t3
		ldx #2
		jsr .trk
.t3:	lda s_mode
		cmp #2
		bne .fo
		jsr .gamepost
.fo:	jmp .filterout

.request:
		ldx s_req
		lda #0
		sta s_req
		lda s_arg
		cpx #1
		beq .rqmus
		cpx #3
		beq .rqgame
#ifdef WITH_PSID
		cpx #5
		beq .rqpsid
#endif

		jsr .silence
		lda #0
		sta s_mode
		rts
.rqmus:
		pha
		jsr .silence
		pla
		sta cur_song
		tay
		lda sg_res,y
		asl
		asl
		asl
		asl
		sta f_res
		lda sg_fb,y
		sta f_base
		lda #0
		sta f_ph
		sta f_div
		lda cur_song
		jsr .startsong
		lda #1
		sta s_mode
		rts
#ifdef WITH_PSID
.rqpsid:
		jsr .silence
		lda #SONG_TITLE
		sta cur_song
		ldx #0
		ldy #0
		lda psid_tramp+6
		jsr psid_tramp+3
		lda #1
		sta psid_on
		sta s_mode
		rts
#endif
.rqgame:
		jsr .silence
		lda sg_res + SONG_BASS
		asl
		asl
		asl
		asl
		sta f_res
		lda #0
		sta sfx_prio
		sta stepflip
		lda #$60
		sta sir_pw
		lda #$a0
		sta sir_pw+1
		lda #1
		sta sir_pws
		sta sir_pws+1
		lda #2
		sta s_mode
		rts

.silence:
#ifdef WITH_PSID
		lda psid_on
		beq .sl0
		ldx #20
		lda #0
.slp:	sta $d400,x
		dex
		bpl .slp
		sta psid_on
.sl0:
#endif
		ldx #0
		lda #0
.sl1:	sta t_act,x
		ldy vo,x
		sta $d404,y
		inx
		cpx #3
		bne .sl1
		sta f_env
		sta f_route
		sta $d415
		sta $d416
		sta $d417
		lda #$1f
		sta $d418
		rts

		// A selects the song. Start only its assigned tracks so a one-voice
		// effect can coexist with the other voices.
.startsong:
		sta cur_song
		asl
		clc
		adc cur_song
		tay
		ldx #0
.ss1:	lda sg_shi,y
		cmp #$ff
		beq .ssn
		clc
		lda sg_slo,y
		adc #<mp_data
		sta t_lo,x
		lda sg_shi,y
		adc #>mp_data
		sta t_hi,x
		clc
		lda sg_llo,y
		adc #<mp_data
		sta t_llo,x
		lda sg_lhi,y
		adc #>mp_data
		sta t_lhi,x
		sty tmpa
		ldy cur_song
		lda sg_speed,y
		sta t_rowlen,x
		lda sg_dyn,y
		sta t_dyn,x
		tya
		sta t_song,x
		ldy tmpa
		lda #1
		sta t_act,x
		lda #2
		sta t_cd,x
		lda #0
		sta t_ins,x
		sta t_gate,x
		sta t_arp,x
		sta t_mode,x
		sta t_pws,x
		sta t_age,x
		lda #$ff
		sta t_goff,x
		sta t_ldi,x
		lda bitm,x
		eor #$ff
		and f_route
		sta f_route
.ssn:	iny
		inx
		cpx #3
		bne .ss1
		rts

		// Advance the filter modulation independently of the note lengths.
.musicpre:
		ldy cur_song
		lda sg_lfo,y
		bne .lfo
		lda sg_fb,y
		sta f_base
		rts

.lfo:	inc f_div
		lda f_div
		cmp #3
		bcc .lfx
		lda #0
		sta f_div
		inc f_ph
		lda f_ph
		bpl .lf2
		eor #$ff
.lf2:	lsr
		clc
		adc #$18
		sta f_base
.lfx:	rts

		// Resolve effect priority before updating the bass line and siren.
.gamepre2:
		lda t_act
		bne .gp0
		sta sfx_prio
.gp0:	lda sfx_req
		beq .nosfx
		ldx #0
		stx sfx_req
		cmp #7
		bcs .nosfx
		tax
		lda sfx_prio_tab,x
		cmp sfx_prio
		bcc .nosfx
		sta sfx_prio
		txa
		cmp #1
		bne .gpgo
		lda stepflip
		eor #1
		sta stepflip
		beq .st1
		lda #7
		bne .gpgo
.st1:	lda #1
.gpgo:	jsr .startsong
.nosfx:	lda snd_bass_on
		beq .nobass
		lda t_act+2
		bne .bassrun
		lda #SONG_BASS
		jsr .startsong
.bassrun:
		lda t_song+2
		bne .fbase
		ldx gspeed
		cpx #4
		bcc .gs1
		ldx #3
.gs1:	lda snd_gsp,x
		sta t_rowlen+2
		jmp .fbase
.nobass:
		lda t_act+2
		beq .fbase
		lda t_song+2
		bne .fbase
		lda #0
		sta t_act+2
		sta $d412
		lda f_route
		and #3
		sta f_route
.fbase:	lda bar
		beq .fb0
		cmp #$a0
		bcs .fbc

		eor #$ff
		clc
		adc #$a0
		clc
		adc #$08
		bne .fbs
.fbc:	lda #$08
		bne .fbs
.fb0:	lda gspeed
		cmp #1
		bne .fbc
		lda #$c0
.fbs:	sta f_base
		rts

.gamepost:
		lda t_act+1
		bne .gpv3
		ldx #0
		jsr .siren
.gpv3:	lda snd_bass_on
		bne .gpend
		lda t_act+2
		bne .gpend
		ldx #1
		jsr .siren
.gpend:	rts

		// X selects which of the two siren channels to update.
.siren:
		lda vsnd+4
		bne .si0
		jmp .sioff
.si0:	lda vsnd+1,x
		bmi .si1
		jmp .sioff
.si1:	and #$7f
		asl
		tay
		cpx #0
		bne .si3
		lda mus_vic+256,y
		sta tmpa
		lda mus_vic+257,y
		jmp .si4
.si3:	lda mus_vic+512,y
		sta tmpa
		lda mus_vic+513,y
.si4:	sta tmpb
		lda vsnd+4
		clc
		adc #1
		cmp #16
		bcc .si5
		lda #15
.si5:	asl
		asl
		asl
		asl
		ora #$08
		sta tmpc
		lda sir_pw,x
		clc
		adc sir_pws,x
		sta sir_pw,x
		cmp #$d0
		bcs .sipf
		cmp #$30
		bcs .sipo
.sipf:	lda #0
		sec
		sbc sir_pws,x
		sta sir_pws,x
.sipo:	ldy sirvo,x
		lda tmpa
		sta $d407,y
		lda tmpb
		sta $d408,y
		lda sir_pw,x
		lsr
		lsr
		lsr
		lsr
		sta $d40a,y
		lda sir_pw,x
		asl
		asl
		asl
		asl
		sta $d409,y
		lda #$02
		sta $d40c,y
		lda tmpc
		sta $d40d,y
		lda #$41
		sta $d40b,y
		rts
.sioff:	ldy sirvo,x
		lda #$40
		sta $d40b,y
		rts

.filterout:
		lda f_base
		clc
		adc f_env
		bcc .fo1
		lda #$ff
.fo1:	sta $d416
		lda f_env
		beq .fo2
		sec
		sbc f_dec
		bcs .fo3
		lda #0
.fo3:	sta f_env
.fo2:	lda f_route
		ora f_res
		and snd_fmask
		sta $d417
		rts

		// Advance a single active track. X remains the track number.
.trk:
		dec t_cd,x
		bne .st
		jmp .fetch
.st:	inc t_age,x
		lda t_age,x
		cmp t_goff,x
		bne .a2
		lda #0
		sta t_gate,x
		jsr .wctrl
.a2:	lda t_mode,x
		bne .modes
.pwp:	lda t_pws,x
		beq .done
		lda t_age,x
		and #1
		bne .done
		lda t_pw,x
		clc
		adc t_pws,x
		sta t_pw,x
		cmp #$e0
		bcs .pwf
		cmp #$20
		bcs .pww
.pwf:	lda #0
		sec
		sbc t_pws,x
		sta t_pws,x
.pww:	jmp .wpw
.done:	rts

.modes:	lda #0
		sta tmpd
		lda t_mode,x
		and #1
		beq .m1

		lda t_age,x
		lsr
		and #3
		sta tmpa
		lda t_arp,x
		sec
		sbc #1
		asl
		asl
		ora tmpa
		tay
		lda mus_arp,y
		tay
		lda mus_note_lo,y
		sta t_flo,x
		lda mus_note_hi,y
		sta t_fhi,x
		lda #1
		sta tmpd
.m1:	lda t_mode,x
		and #2
		beq .m2
		dec t_sw,x
		ldy t_ins,x
		lda t_flo,x
		clc
		adc mi_swlo,y
		sta t_flo,x
		lda t_fhi,x
		adc mi_swhi,y
		sta t_fhi,x
		lda #1
		sta tmpd
		lda t_sw,x
		bne .m2
		lda t_mode,x
		and #$fd
		sta t_mode,x
.m2:	lda t_flo,x
		sta tmpa
		lda t_fhi,x
		sta tmpb
		lda t_mode,x
		and #4
		beq .m3
		lda t_vd,x
		beq .v1
		dec t_vd,x
		jmp .m3
.v1:	lda #1
		sta tmpd
		inc t_vph,x
		lda t_vph,x
		and #7
		sta tmpc
		tay
		lda vib_mag,y
		beq .m3
		sta tmpe
		lda t_q,x
		sta tmpf
		lda #0
		sta tmpi
		lda tmpe
		cmp #2
		bne .v2
		asl tmpf
		rol tmpi
.v2:	lda tmpc
		and #4
		bne .v3
		lda tmpa
		clc
		adc tmpf
		sta tmpa
		lda tmpb
		adc tmpi
		sta tmpb
		jmp .m3
.v3:	lda tmpa
		sec
		sbc tmpf
		sta tmpa
		lda tmpb
		sbc tmpi
		sta tmpb
.m3:	lda tmpd
		beq .m4
		ldy vo,x
		lda tmpa
		sta $d400,y
		lda tmpb
		sta $d401,y
.m4:	jmp .pwp

.wpw:	lda t_pw,x
		lsr
		lsr
		lsr
		lsr
		sta tmpd
		lda t_pw,x
		asl
		asl
		asl
		asl
		ldy vo,x
		sta $d402,y
		lda tmpd
		sta $d403,y
		rts

.wctrl:	ldy t_ins,x
		lda mi_ctrl,y
		ora t_gate,x
		ldy vo,x
		sta $d404,y
		rts

		// Patch absolute reads to the current event stream. This keeps the
		// interpreter independent of foreground pointer registers.
.fetch:
		lda t_lo,x
		sta .r0 + 1
		sta .r1 + 1
		sta .r2 + 1
		sta .r3 + 1
		clc
		adc #4
		sta t_lo,x
		lda t_hi,x
		sta .r0 + 2
		sta .r1 + 2
		sta .r2 + 2
		sta .r3 + 2
		bcc .fx0
		inc t_hi,x
.fx0:	ldy #0
.r0:	lda $ffff,y
		cmp #$ff
		bcc .f1
		jmp .fend
.f1:	sta tmpa
		ldy #1
.r1:	lda $ffff,y
		bpl .i1

		and #$7f
		sta t_ins,x
		lda t_llo,x
		sta t_lo,x
		lda t_lhi,x
		sta t_hi,x
		jmp .i2
.i1:	sta t_ins,x
.i2:	ldy #2
.r2:	lda $ffff,y
		sta t_cd,x
		ldy #3
.r3:	lda $ffff,y
		sta t_goff,x
		bne .fd1
		jmp .fdyn
.fd1:	lda #0
		sta t_age,x
		sta t_mode,x
		lda tmpa
		bne .fnote
		sta t_gate,x
		jmp .wctrl
.fnote:	lda #1
		sta t_gate,x
		lda tmpa
		bmi .farp
		tay
		lda mus_note_lo,y
		sta t_flo,x
		lda mus_note_hi,y
		sta t_fhi,x
		lda #0
		sta tmpc
		beq .fi
.farp:	and #$7f
		tay
		iny
		tya
		sta t_arp,x
		sta tmpc
		dey
		tya
		asl
		asl
		tay
		lda mus_arp,y
		tay
		lda mus_note_lo,y
		sta t_flo,x
		lda mus_note_hi,y
		sta t_fhi,x
.fi:	ldy t_ins,x
		tya
		cmp t_ldi,x
		beq .fsame
		jsr .ldins
		ldy t_ins,x
.fsame:	lda mi_fl,y
		and #2
		beq .ff
		lda mi_fe,y
		sta f_env
		lda mi_fd,y
		sta f_dec
.ff:	lda tmpc
		beq .fpl
		lda #1
		sta t_mode,x
		bne .fw
.fpl:	lda mi_mode,y
		sta t_mode,x
		beq .fw
		and #2
		beq .fs
		lda mi_swn,y
		sta t_sw,x
.fs:	lda t_mode,x
		and #4
		beq .fw

		lda t_flo,x
		asl
		lda t_fhi,x
		rol
		sta tmpj
		lda mi_vib,y
		cmp #2
		lda tmpj
		bcc .fq1
		asl
		bcc .fq1
		lda #$ff
.fq1:	sta t_q,x
		lda mi_vibd,y
		sta t_vd,x
		lda #0
		sta t_vph,x

.fw:	lda mi_ctrl,y
		ora #1
		sta tmpa
		ldy vo,x
		lda t_flo,x
		sta $d400,y
		lda t_fhi,x
		sta $d401,y
		lda tmpa
		sta $d404,y
		rts

		// Load the instrument parameters before starting a new note.
.ldins:	lda t_ins,x
		sta t_ldi,x
		tay
		lda mi_pw,y
		sta t_pw,x
		lda mi_pws,y
		sta t_pws,x
		lda mi_fl,y
		and #1
		beq .fr0
		lda f_route
		ora bitm,x
		jmp .fr1
.fr0:	lda bitm,x
		eor #$ff
		and f_route
.fr1:	sta f_route
		lda mi_pwl,y
		sta tmpi
		lda mi_pwh,y
		sta tmpj
		lda mi_ad,y
		sta tmpf
		lda mi_sr,y
		sta tmpg
		ldy vo,x
		lda tmpi
		sta $d402,y
		lda tmpj
		sta $d403,y
		lda tmpf
		sta $d405,y
		lda tmpg
		sta $d406,y
		rts

.fdyn:	ldy t_cd,x
		lda #0
.fm:	clc
		adc t_rowlen,x
		dey
		bne .fm
		sta t_cd,x
		sec
		sbc #1
		bne .fm2
		lda #1
.fm2:	sta t_goff,x
		jmp .fd1

.fend:	lda #0
		sta t_act,x
		sta t_gate,x
		sta t_mode,x
		lda bitm,x
		eor #$ff
		and f_route
		sta f_route
		jmp .wctrl
}

#pragma optimize(pop)

#pragma compile("sound.c")

#endif
