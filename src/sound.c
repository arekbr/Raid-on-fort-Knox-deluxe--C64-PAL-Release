// Foreground sound commands and SID player state. The raster interrupt
// consumes each request at the end of a frame.

#include "sound.h"

#pragma data(mazedata)
#include "music/music_data.h"
#pragma data(data)

#pragma section(sndbss, 0, , , bss)
#pragma region(sndbss, 0x5400, 0x5470, , , { sndbss })
#pragma bss(sndbss)

__export volatile char t_act[3];
__export volatile char t_lo[3];
__export volatile char t_hi[3];
__export volatile char t_llo[3];
__export volatile char t_lhi[3];
__export volatile char t_ldi[3];
__export volatile char t_ins[3];
__export volatile char t_cd[3];
__export volatile char t_goff[3];
__export volatile char t_note[3];
__export volatile char t_arp[3];
__export volatile char t_mode[3];
__export volatile char t_age[3];
__export volatile char t_flo[3];
__export volatile char t_fhi[3];
__export volatile char t_pw[3];
__export volatile char t_pws[3];
__export volatile char t_sw[3];
__export volatile char t_vd[3];
__export volatile char t_vph[3];
__export volatile char t_q[3];
__export volatile char t_gate[3];
__export volatile char t_rowlen[3];
__export volatile char t_dyn[3];
__export volatile char t_song[3];

__export volatile char s_mode;
__export volatile char s_req;
__export volatile char s_arg;
__export volatile char cur_song;
__export volatile char f_base;
__export volatile char f_env;
__export volatile char f_dec = 1;
__export volatile char f_route;
__export volatile char f_res;
__export volatile char f_ph;
__export volatile char f_div;
__export volatile char snd_bass_on = 1;
#ifdef WITH_PSID
__export volatile char psid_on;
__export char psid_tramp[7];
#endif
__export volatile char snd_fmask = 0xff;
__export volatile char sfx_prio;
__export volatile char stepflip;
__export volatile char sir_pw[2];
__export volatile char sir_pws[2];
__export volatile char tmpa, tmpb, tmpc, tmpd, tmpe, tmpf, tmpg, tmpi, tmpj;

#pragma bss(bss)

__export const char vo[3] = {0, 7, 14};
__export const char sirvo[2] = {0, 7};
__export const char bitm[3] = {1, 2, 4};
__export const char vib_mag[8] = {0, 1, 2, 1, 0, 1, 2, 1};

__export const char sfx_prio_tab[8] = {0, 1, 2, 2, 3, 4, 4, 0};

void sound_init(void)
{
	s_mode = 0;
	s_req = 0;
	for (char i = 0; i < 3; i++)
		t_act[i] = 0;
	for (char i = 0; i < 25; i++)
		((volatile char *)0xd400)[i] = 0;
	((volatile char *)0xd418)[0] = 0x1f;
}

void sound_game(char on)
{
	s_req = 0;
	s_arg = 0;
	s_req = on ? REQ_GAME : REQ_GAMEOFF;
}

#ifdef WITH_PSID
#pragma code(mazedata)
#endif
__noinline void music_play(char id)
{
	s_req = 0;
#ifdef WITH_PSID
	if (id == MUS_TITLE)
	{
		s_req = REQ_PSID;
		return;
	}
#endif
	s_arg = SONG_TITLE + id;
	s_req = REQ_MUSIC;
}

void music_stop(void)
{
	s_req = REQ_STOP;
}

void sound_bass_toggle(void)
{
	snd_bass_on ^= 1;
}

char music_playing(void)
{
	if (s_req == REQ_MUSIC)
		return 1;
#ifdef WITH_PSID
	if (s_req == REQ_PSID)
		return 1;
#endif
	if (s_mode != 1)
		return 0;
#ifdef WITH_PSID
	if (psid_on)
		return 1;
#endif
	return t_act[0] | t_act[1] | t_act[2];
}
#ifdef WITH_PSID
#pragma code(code)
#endif

#ifdef WITH_PSID
#include "engine.h"
#include "psid.h"
#define PSID_STORE 0x6800u
#pragma section(psidcopy, 0)
#pragma region(psidcopy, PSID_STORE, 0x7300, , , { psidcopy })
#pragma data(psidcopy)
__export const char psid_blob[] = {
#embed "psid_blob.bin"
};
#pragma data(data)

#pragma code(mazedata)
// Two absolute jumps let the IRQ call the selected player with its own init
// and play addresses. Copy the tune before the bitmap is drawn.
void psid_install(void)
{
	psid_tramp[0] = 0x4c;
	psid_tramp[1] = PSID_PLAY & 255;
	psid_tramp[2] = PSID_PLAY >> 8;
	psid_tramp[3] = 0x4c;
	psid_tramp[4] = PSID_INIT & 255;
	psid_tramp[5] = PSID_INIT >> 8;
	psid_tramp[6] = PSID_SONG;
	char *d = (char *)PSID_LOAD;
	const char *s = (const char *)PSID_STORE;
	for (unsigned n = PSID_LEN; n; n--)
		*d++ = *s++;
}

void psid_stop(void)
{
	if (!psid_on && s_req != REQ_PSID)
		return;
	s_req = REQ_STOP;
	for (char i = 0; i < 4 && s_req; i++)
		wait_frame();
	sound_init();
}
#pragma code(code)
#endif
