/* What this phone's own software offers, by address. Found by running the
 * firmware (J072F_5_60D_8W_BT_7003...MT6260_S00) in a simulator. */
#ifndef PHONE_H
#define PHONE_H
#include <stdint.h>

typedef uint16_t wchar;

/* Screens. An entry function runs again each time its screen comes back,
 * for example after a call. */
#define screen_enter  ((int (*)(uint32_t group, uint32_t id, void (*leave)(void), void (*enter)(void), int type))0xF02A0515)
#define screen_close  ((void (*)(void))0xF0297AA9)              /* one step back */
#define LOOK_AGAIN    (*(volatile unsigned char *)0xF00F02A4)  /* 1 = the player reads the card again */
#define PLAYER_GROUP  0x897B
#define group_close   ((int (*)(int))0xF02A8B35)
#define go_home       ((void (*)(void))0xF029402D)              /* as the red key does: closes all */
/* Puts the screen light on, or lets it burn longer when it is on already. */
#define light_on       ((void (*)(int))0x103A5C11)
#define MENU_GROUP    (*(volatile uint16_t *)0xF00F662E)
#define MENU_SCREEN   0xBB4Bu
#define open_menu     ((void (*)(void))0x103F2B35)              /* the menu, as from the first screen */
#define layers_on     ((void (*)(void))0xF02643BD)
#define layer_base    ((void (*)(uint32_t *layer))0xF0261875)
#define layer_active  ((void (*)(uint32_t layer))0xF026164D)
#define layers_shown  ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t, int, int))0xF0260DE9)
#define layers_show   ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t, int, int, int, int, int, int))0xF0261BBD)
/* The place in the phone's code that sends a whole new picture, and the number of the
 * screen it drew last */
#define SHOW_WHOLE    0x103A1F51u
#define BACK_CLOCK    0x104669D7u     /* what called that, on the stack, when the back screen gets its clock */
#define SCREEN_DRAWN  (*(volatile uint32_t *)0xF010A5CCu)
/* The colour of the text of the chosen line in lists: red, green, blue, 100 */
#define FOCUS_TEXT    0xF03665CCu
#define HOME_SCREEN   0x6CF0u
#define DIAL_SCREEN   0x6D75u
/* The phone's own way to set its clock: seconds, minutes, hours, day, month, weekday
 * (0 = Sunday), year from 2000. After it the alarms have to be set again. */
#define set_clock    ((void (*)(const uint8_t *))0x102D7B31)
#define alarms_again ((void (*)(void))0x1030EFC5)
#define FILES_SCREEN  0x982Du
#define RECORDER_SCREEN 0x870Eu
#define BROWSER_SCREEN 0xBB58u
#define PANEL_SCREEN  0xBB51u
#define RADIO_SCREENS 0x883u             /* 0x8836 and 0x883D, without the last digit */
#define OFF_SCREEN 0xBB55u              /* Lock, Back, Restart, Power off; which one: */
#define OFF_CHOSEN (*(volatile uint8_t *)0xF0137B69u)
#define POPUP_SCREEN 0x1701u
#define PLAYER_SCREEN 0x8964u
/* The player looks for songs in a folder and those inside it, a step at a time. This
 * screen comes when the search is ready to start, with the folder in SONGS_IN. */
#define SEARCH_SCREEN 0x896Du
#define SONGS_IN      ((wchar *)0xF00F1C74)     /* E:\ */

/* The player's list of options gets one more entry. The phone knows a list by a number;
 * it has 16 bytes for each: the list it is in, how many entries, a kind, its text, and
 * where the numbers of the entries are. SONGS_ENTRY is one that the phone never shows
 * and does nothing with; its text is that of a message about MRE apps, made ours. */
#define LIST_SCREEN    0x6311u
#define PLAYER_LIST    0x897Cu
#define SONGS_ENTRY    0x897Bu
#define SPARE_TEXT     0x7EE4u
#define LIST_RECORD(n) (0xF0329D94u + 16 * ((n) - PLAYER_LIST))
#define LIST_CHOSEN    (*(volatile uint16_t *)0xF00F96E0)      /* in the first open list */
#define text_of        ((wchar *(*)(uint32_t))0xF029A831)
#define VOLUME_SCREEN 0xBB52u
#define VOLUME_LEVEL  (*(volatile uint8_t *)0xF0157E20u)        /* 0 to 7 */
#define SOUND_MODE    (*(volatile uint8_t *)0xF0157E08u)        /* 3 = only vibrates, 2 = silent */
#define sound_mode    ((void (*)(int mode, int))0x10389AB9)    /* 1 = with sound */
#define ring_level    ((void (*)(uint32_t))0x1038AB4D)

/* The music player goes on without its screen. */
#define PLAYER_STATE  (*(volatile uint8_t *)0xF00F2731u)        /* 1 = plays, 2 = waits */
#define PLAYER_STARTS (*(volatile uint8_t *)0xF00F2740u)        /* 1 = the next song begins in a moment */
#define PLAYER_VOLUME (*(volatile uint8_t *)0xF00F274Du)        /* 0 to 16; at 0 the last one stays */
#define player_volume(n) ((void (*)(int, uint32_t))0x103A3899)(6, 0xC0 | (n))
#define player_waits  ((void (*)(void))0x103CB439)
#define player_goes   ((void (*)(void))0x103CBC2D)
#define player_starts ((void (*)(void))0x1036F635)
/* What its arrow to the right does; it asks for two signs that the key was pressed. */
#define player_next() (*(volatile uint8_t *)0xF013634Cu = 1, *(volatile uint16_t *)0xF008DF22u = 2, \
                       ((void (*)(int))0x103E9049)(1))
#define radio_plays   ((int (*)(void))0x1039E585)
#define radio_power   ((void (*)(int))0x103CC701)
#define RADIO_VOLUME  (*(volatile uint8_t *)0xF00F31EFu)        /* 0 to 6, 0 = silent */
#define radio_volume  ((int (*)(uint32_t, int))0x103C3C19)
#define calls_now     ((int (*)(int, int, void *))0x103A5A31)

/* 0 = closed. The phone changes it when the cover moves. */
#define COVER_OPEN    (*(volatile uint8_t *)0xF0149FA8u)
/* Pictures go to the back screen between these two */
#define to_back       ((void (*)(void))0xF02CC32D)
#define to_main       ((void (*)(void))0xF02CC295)
#define back_again    ((void (*)(void))0x10467D79)              /* draws the back screen anew */
/* The main screen is made of two pictures, the second lies over the first. */
#define MAIN_LAYER    0xF00CA968u
#define OVER_LAYER    0xF00CAC08u
#define BACK_LAYER    0xF00CAAB8u
#define timer_start   ((void (*)(uint32_t ms, void (*f)(void)))0xF02C6F59)

/* Files. Folders end in \, names are 16-bit letters, errors are below 0. */
#define fs_open   ((int (*)(const wchar *, uint32_t))0x10036035)
#define fs_close  ((int (*)(int))0x1003603F)
#define fs_read   ((int (*)(int, void *, uint32_t, uint32_t *))0x100322D5)
#define fs_write  ((int (*)(int, const void *, uint32_t, uint32_t *))0x10034599)
#define fs_seek   ((int (*)(int, int, int))0x10049EFD)
#define fs_size   ((int (*)(int, uint32_t *))0x100301EB)
/* The last argument of both is where a 64-bit size goes; it must be passed, 0 = not wanted. */
#define fs_first  ((int (*)(const wchar *, uint32_t, uint32_t, void *, wchar *, uint32_t, void *))0xF0260071)
#define fs_next   ((int (*)(int, void *, wchar *, uint32_t, void *))0xF0260211)
#define fs_done   ((int (*)(int))0xF0261037)
/* The phone's own sound recorder (mdi_audio). kind 0x1A is what its Recorder app
 * makes at good quality: .wav, IMA ADPCM, 16000 a second, about 8 KB a second.
 * done(result, user) is called when it ends, by itself or by record_stop(). The limits
 * are bytes and seconds, 0 = none. record_start() gives 0 when it began. */
#define record_start ((int (*)(const wchar *, int kind, int quality, void (*done)(int, int), int user, \
                               uint32_t bytes, uint32_t seconds))0x103EFA61)
#define record_stop  ((int (*)(void))0x10407BED)
#define SOUND_STATE  (*(volatile uint8_t *)0xF015B5F3)   /* 3 or 4 = recording */
#define SOUND_KIND   (*(volatile uint8_t *)0xF015B5F4)   /* 5 = a recording */
enum { FS_READ_ONLY = 0x100, FS_SHARED = 0x200, FS_EMPTY = 0x20000 /* a new or emptied file */ };
#define CARD_DRIVE 'E'

/* Before every key, and after it, the phone calls a list of functions. One
 * that returns 2 keeps the key from everything else. */
struct key_event { uint16_t id, size; uint32_t user; uint8_t code, type; };
#define KEY_LIST  (*(void ***)(0xF008E47Cu + 106 * 12 + 4))
enum { KEY_DOWN, KEY_UP, KEY_LONG, KEY_REPEAT };
#define SHUT_LIST (*(void ***)(0xF008EB48u + 4))       /* the same for the cover that closes */
#define FIRST_SHUT ((int (*)(const struct key_event *))0x10307479)
#define KEY_EVENT 0x24          /* id of the keys; the light has others */

/* What the phone knows. The table has 36 bytes for each small sign at the top:
 * the last number is the picture that is shown now. Signs 0 and 2: the bars. */
#define BATTERY_LEVEL (*(volatile uint8_t *)0xF0149B81)           /* 0 to 4 */
#define network_of    ((const uint8_t *(*)(uint32_t sim))0x103A274D)    /* sim = 1 or 2 */
#define SIGNAL_BARS(sim) (*(volatile uint8_t *)(0xF00D3830 + 36 * 2 * ((sim) - 1) + 32))
#define new_messages  ((int (*)(void))0x10397FB5)

/* The phone's own apps, as its menu opens them */
static const uint32_t phone_apps[] = {
	0x10426A8D, /* CALLS */    0x103B4D71, /* CONTACTS */ 0x10318F31, /* MESSAGES */
	0x103847A1, /* CAMERA */   0x10316959, /* GALLERY */  0x10319085, /* VIDEO */
	0x103B3339, /* MUSIC */    0x103B3351, /* RADIO */    0x103B2909, /* CLOCK */
	0x103AB1A9, /* FILES */    0x103B3BF5, /* RECORDER */ 0x10316A19, /* QRCODE */
	0x10316A09, /* BROWSER */  0x103BA809, /* EMAIL */    0x10316A2D, /* STORE */
	0x10316A11, /* NEWS */     0x10316A51, /* WEATHER */  0x103BE781, /* PHONESET */
};
#endif
