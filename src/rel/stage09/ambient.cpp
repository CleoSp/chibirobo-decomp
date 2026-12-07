#include "Version.h"
#include "game/hsd_jobj.h"

// CGame
extern "C" u8 lbl_8025C400[];
#define GAME_AT(off) (lbl_8025C400 + (off))
#if defined(VERSION_JP)
#define SOUND() GAME_AT(0xE713C)
#else
#define SOUND() GAME_AT(0xE7E24)
#endif

extern "C" {
s32 HSD_Randi(s32 max);
void fn_8001E044(void* p, const char* name);
s32 fn_8001E6C8(void* p, s32 id);
void fn_8001E904(void* p, s32 id, s32 v);
void HSD_AudioSFXSetPanByID(s32 id, s32 v);
s32 fn_8001DF00(void* p, void* q, s32 v);
void fn_8001E468(void* p, s32 id, s32 v, s32 w);
void fn_8001E660(void* p, s32 id);

// rel/ana.cpp
void DrawAnas(void);
void UpdateAnas(s32 dt);
void InitAnas(void);
s32 CmdAttachAnaToRobo(s32 cmd, s32 argc, s32* argv);
s32 CmdSetAnaRotY(s32 cmd, s32 argc, s32* argv);
s32 CmdSetAnaJObj(s32 cmd, s32 argc, s32* argv);
s32 CmdPlantTane(s32 cmd, s32 argc, s32* argv);
s32 CmdFindNearestAna(s32 cmd, s32 argc, s32* argv);
s32 CmdSetTutiAna(s32 cmd, s32 argc, s32* argv);
s32 CmdAddAna(s32 cmd, s32 argc, s32* argv);
s32 CmdDropHeldObj(s32 cmd, s32 argc, s32* argv);
}

// one running sound script, commands are pairs or triples of ints
class AmbientSeq {
public:
	AmbientSeq() { data = NULL; }

	s32* data; // _00
	s32 pos;   // _04
	s32 wait;  // _08
};

struct AmbientPlayer {
	u8 _00;              // _00
	AmbientSeq seqs[10]; // _04
	s32 _7C;             // _7C
	s32* _80;            // _80
	s32 _84;             // _84

	void Start(s32* data)
	{
		AmbientSeq* seq = seqs;
		u32 i;
		for (i = 0; i < 10; i++, seq++) {
			if (seq->data == NULL) {
				seq->data = data;
				seq->pos  = 0;
				seq->wait = 0;
				break;
			}
		}
	}
};

extern "C" {
static s32 ambientTrafficCarLr[]            = { 5, 1000, 2000, 1, 0x60003, 2, 0x60003, 5, 3000, 6000, 0 };
static s32 ambientTrafficCarRl[]            = { 5, 2000, 3000, 1, 0x60004, 2, 0x60004, 5, 3000, 6000, 0 };
static s32 ambientTrafficDump[]             = { 5, 3000, 4000, 1, 0x60002, 2, 0x60002, 5, 3000, 6000, 0 };
static s32 ambientConstructionNoko[]        = { 3, 3000, 1, 0x130002, 4, 0x130002, 0 };
static s32 ambientConstructionHammer1[]     = { 1, 0x130000, 2, 0x130000, 3, 300, 0 };
static s32 ambientConstructionHammer2[]     = { 3, 500, 1, 0x130001, 2, 0x130001, 0 };
static s32 ambientConstructionHammer1Fast[] = { 1, 0x130000, 2, 0x130000, 3, 100, 0 };
static s32 ambientConstructionHammer2Fast[] = { 3, 200, 1, 0x130001, 4, 0x130001, 0 };
static s32 ambientNeighborMower[]           = {
    3,  500, 1,   0x140001, 3,        1000,     4,   0x140001, 1,   0x140002, 2,        0x140002, 3,   500, 1,        0x140000,
    5,  70,  100, 1,        0x140000, 5,        70,  100,      1,   0x140000, 5,        70,       100, 1,   0x140000, 5,
    70, 100, 1,   0x140000, 5,        70,       100, 3,        200, 1,        0x140000, 5,        70,  100, 1,        0x140000,
    5,  70,  100, 1,        0x140000, 5,        70,  100,      1,   0x140000, 5,        70,       100, 1,   0x140000, 5,
    70, 100, 3,   200,      1,        0x140000, 5,   70,       100, 1,        0x140000, 5,        70,  100, 1,        0x140000,
    5,  70,  100, 1,        0x140000, 5,        70,  100,      1,   0x140000, 5,        70,       100, 0,
};
static s32 ambientNightHowling[] = { 5, 1000, 1500, 1, 0x150000, 2, 0x150000, 5, 500, 1000, 0 };
static s32 ambientNightCricket[] = { 5, 100, 500, 1, 0x150001, 5, 500, 1500, 4, 0x150001, 5, 500, 1000, 0 };
static s32 ambientNatureBirds1[] = { 0x130003, 0x130004, 0x130005, 0x130006, 0x130007 };
static s32 ambientNatureBirds2[] = { 0x140003, 0x140004, 0x140005, 0x140006, 0x140007 };

s32 CmdSetAmbientSound(s32 cmd, s32 argc, s32* argv);
void DrawStage(s32 dt);
void UpdateStage(s32 dt);
void InitStage(s32 dt);
void AmbientSeq_Update(AmbientSeq* seq, s32 dt);
}

typedef void (*RelSlotFunc)(s32 arg);
typedef s32 (*RelCmdFunc)(s32 cmd, s32 argc, s32* argv);

extern "C" {
RelSlotFunc _prolog_slots[7] = { InitStage, UpdateStage, DrawStage };
RelCmdFunc _prolog_cmds[]    = {
    CmdSetAmbientSound, CmdAddAna,     CmdSetTutiAna,  CmdFindNearestAna,  CmdPlantTane,
    CmdSetAnaJObj,      CmdSetAnaRotY, CmdDropHeldObj, CmdAttachAnaToRobo, NULL,
};
}

static AmbientPlayer ambient;

/**
 * @note Address: stage09 .text 0x0
 * @note Size: 0x730
 */
extern "C" s32 CmdSetAmbientSound(s32 cmd, s32 argc, s32* argv)
{
	switch (argv[0]) {
	case 0:
		if (argc >= 2) {
			if (argv[1] != 0) {
				void* sound;
				ambient._00 = 1;
				sound       = SOUND();
				if (fn_8001E6C8(sound, 0x140001) != 0) {
					fn_8001E660(sound, 0x140001);
				}
			} else {
				ambient._00 = 0;
			}
		} else {
			ambient._00 = 1;
		}
		break;
	case 1:
		fn_8001E044(SOUND(), "sfx_uraniwa_ambient1.ssm");
		ambient.Start(ambientConstructionHammer1);
		ambient.Start(ambientConstructionHammer2);
		ambient.Start(ambientConstructionNoko);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient._7C = HSD_Randi(600) + 600;
		ambient._80 = ambientNatureBirds1;
		ambient._84 = 5;
		break;
	case 2:
		fn_8001E044(SOUND(), "sfx_uraniwa_ambient1.ssm");
		ambient.Start(ambientConstructionHammer1Fast);
		ambient.Start(ambientConstructionHammer2Fast);
		ambient.Start(ambientConstructionNoko);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient._7C = HSD_Randi(600) + 600;
		ambient._80 = ambientNatureBirds1;
		ambient._84 = 5;
		break;
	case 3:
		fn_8001E044(SOUND(), "sfx_uraniwa_ambient2.ssm");
		ambient.Start(ambientNeighborMower);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient._7C = HSD_Randi(600) + 600;
		ambient._80 = ambientNatureBirds2;
		ambient._84 = 5;
		break;
	case 4:
		fn_8001E044(SOUND(), "sfx_uraniwa_ambient3.ssm");
		ambient.Start(ambientNightHowling);
		ambient.Start(ambientNightCricket);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		break;
	default:
		return 0;
	}
	return 0;
}

// CmdSetAmbientSound

/**
 * @note Address: stage09 .text 0x730
 * @note Size: 0x20
 */
extern "C" void DrawStage(s32 dt)
{
	DrawAnas();
}

/**
 * @note Address: stage09 .text 0x750
 * @note Size: 0x1AC
 */
extern "C" void UpdateStage(s32 dt)
{
	void* sound = SOUND();
	Vec pos;
	u32 i;

	if (fn_8001E6C8(sound, 0x12001A) != 0) {
		HSD_AudioSFXSetPanByID(0x12001A, 0);
	}
	if (fn_8001E6C8(sound, 0x12001B) != 0) {
		HSD_AudioSFXSetPanByID(0x12001B, 0xFE);
	}
	pos.x = 458.0f;
	pos.y = 0.0f;
	pos.z = -555.5f;
	if (fn_8001E6C8(sound, 0x60005) != 0) {
		fn_8001E468(sound, 0x60005, fn_8001DF00(sound, &pos, 4), 0);
	}
	if (!ambient._00) {
		for (i = 0; i < 10; i++) {
			AmbientSeq* seq = &ambient.seqs[i];
			if (seq->data != NULL) {
				AmbientSeq_Update(seq, dt);
			}
		}
		if (ambient._80 != NULL) {
			ambient._7C -= dt;
			if (ambient._7C <= 0) {
				fn_8001E904(sound, ambient._80[HSD_Randi(ambient._84)], 0xFF);
				ambient._7C = HSD_Randi(600) + 600;
			}
		}
	}
	UpdateAnas(dt);
}

// UpdateStage

/**
 * @note Address: stage09 .text 0x8FC
 * @note Size: 0x84
 */
extern "C" void InitStage(s32 dt)
{
	u32 i;

	// NONMATCHING: retail loads the zero before mtctr and keeps it in r4, base in r5, regalloc only
	for (i = 0; i < 10; i++) {
		AmbientSeq* seq = &ambient.seqs[i];
		seq->data       = NULL;
		seq->pos        = 0;
		seq->wait       = 0;
	}
	ambient._00 = 0;
	ambient._80 = NULL;
	ambient._84 = 0;
	InitAnas();
}

// InitStage

/**
 * @note Address: stage09 .text 0x980
 * @note Size: 0x21C
 */
extern "C" void AmbientSeq_Update(AmbientSeq* seq, s32 dt)
{
	void* sound;
	bool cont;

	if (seq->wait > 0) {
		seq->wait -= dt;
		if (seq->wait > 0) {
			return;
		}
	}
	cont  = true;
	sound = SOUND();
	while (cont) {
		s32* cmd = &seq->data[seq->pos];
		switch (cmd[0]) {
		case 0:
			seq->pos  = 0;
			seq->wait = 0;
			break;
		case 1:
			fn_8001E904(sound, cmd[1], 0xFF);
			seq->pos += 2;
			break;
		case 2:
			if (fn_8001E6C8(sound, cmd[1]) != 0) {
				cont = false;
			} else {
				seq->pos += 2;
			}
			break;
		case 3:
			cont      = false;
			seq->wait = (60.0f * cmd[1]) / 100.0f;
			seq->pos += 2;
			break;
		case 4:
			fn_8001E660(sound, cmd[1]);
			seq->pos += 2;
			break;
		case 5: {
			// random wait between the two args, in hundredths of a second
			s32 time  = seq->data[seq->pos + 1] + HSD_Randi(cmd[2] - cmd[1]);
			cont      = false;
			seq->wait = (60.0f * time) / 100.0f;
			seq->pos += 3;
			break;
		}
		}
	}
}

/**
 * @note Address: stage09 .text 0xB9C
 * @note Size: 0x40
 */
// fn_11_B9C

/**
 * @note Address: stage09 .text 0xBDC
 * @note Size: 0xC
 */
// fn_11_BDC
