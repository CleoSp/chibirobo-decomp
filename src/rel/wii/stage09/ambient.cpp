#include "game/wii/cgame.h"
#include "rel/wii/ana.h"

class AmbientSeq {
public:
	AmbientSeq() { data = NULL; }

	s32* data;
	s32 pos;
	s32 wait;
};

extern "C" void AmbientSeq_Update(AmbientSeq* seq, s32 dt);

class AmbientPlayer {
public:
	u8 mPaused;
	AmbientSeq seqs[10];
	s32 mBirdTimer;
	s32* mBirdSounds;
	s32 mBirdSoundCount;

	void Clear()
	{
		for (u32 i = 0; i < 10; i++) {
			seqs[i].data = NULL;
			seqs[i].pos  = 0;
			seqs[i].wait = 0;
		}
		mPaused         = 0;
		mBirdSounds     = NULL;
		mBirdSoundCount = 0;
	}

	void Update(s32 dt);

	void Start(s32* data)
	{
		for (u32 i = 0; i < 10; i++) {
			AmbientSeq* seq = &seqs[i];
			if (seq->data == NULL) {
				seq->data = data;
				seq->pos  = 0;
				seq->wait = 0;
				break;
			}
		}
	}
};

// NONMATCHING: the sound and zero registers differ.
extern "C" void AmbientSeq_Update(AmbientSeq* seq, s32 dt)
{
	XSound* sound;
	bool cont;

	if (seq->wait > 0) {
		seq->wait -= dt;
		if (seq->wait > 0) {
			return;
		}
	}
	cont  = true;
	sound = &gGame.mSound;
	while (cont) {
		s32* cmd = &seq->data[seq->pos];
		switch (cmd[0]) {
		case 0:
			seq->pos  = 0;
			seq->wait = 0;
			break;
		case 1:
			PlayWiiSoundEffect(sound, cmd[1], 1.0f, 0.0f);
			seq->pos += 2;
			break;
		case 2:
			if (IsWiiSfxPlaying(sound, cmd[1]) != 0) {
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
			StopWiiSfx(sound, cmd[1], 0.0f);
			seq->pos += 2;
			break;
		case 5: {
			s32 range = cmd[2] - cmd[1];
			s32 time  = seq->data[seq->pos + 1] + rand() % range;
			cont      = false;
			seq->wait = (60.0f * time) / 100.0f;
			seq->pos += 3;
			break;
		}
		}
	}
}

// NONMATCHING: retail reads the bird sound count before it calls rand().
void AmbientPlayer::Update(s32 dt)
{
	if (mPaused) {
		return;
	}
	for (u32 i = 0; i < 10; i++) {
		AmbientSeq* seq = &seqs[i];
		if (seq->data != NULL) {
			AmbientSeq_Update(seq, dt);
		}
	}
	if (mBirdSounds != NULL) {
		mBirdTimer -= dt;
		if (mBirdTimer <= 0) {
			s32 index = rand() % mBirdSoundCount;
			PlayWiiSoundEffect(&gGame.mSound, mBirdSounds[index], 1.0f, 0.0f);
			mBirdTimer = rand() % 600 + 600;
		}
	}
}

static AmbientPlayer ambient;

// NONMATCHING: retail keeps the ambient player's address in r4 and the clear cursor in r3.
extern "C" s32 Stage09_Init(s32 dt)
{
	ambient.Clear();
	InitAnas();
	return 1;
}

extern "C" s32 Stage09_Update(s32 dt)
{
	Vec pos;

	IsWiiSfxPlaying(&gGame.mSound, 0x554);
	IsWiiSfxPlaying(&gGame.mSound, 0x555);
	pos.x = 458.0f;
	pos.y = 0.0f;
	pos.z = -555.5f;
	if (IsWiiSfxPlaying(&gGame.mSound, 0x400)) {
		SetWiiSfxVolume(&gGame.mSound, 0x400, GetSoundVolumeAtPosition(&gGame.mSound, &pos, 4), 0.0f);
	}
	ambient.Update(dt);
	UpdateAnas(dt);
	return 1;
}

extern "C" s32 Stage09_Draw(s32 dt)
{
	DrawAnas();
	return 1;
}

extern "C" s32 Stage09_Exit(s32 dt)
{
	ExitAnas();
	return 1;
}

static s32 ambientTrafficCarLr[]            = { 5, 1000, 2000, 1, 0x3FE, 2, 0x3FE, 5, 3000, 6000, 0 };
static s32 ambientTrafficCarRl[]            = { 5, 2000, 3000, 1, 0x3FF, 2, 0x3FF, 5, 3000, 6000, 0 };
static s32 ambientTrafficDump[]             = { 5, 3000, 4000, 1, 0x3FD, 2, 0x3FD, 5, 3000, 6000, 0 };
static s32 ambientConstructionNoko[]        = { 3, 3000, 1, 0x569, 4, 0x569, 0 };
static s32 ambientConstructionHammer1[]     = { 1, 0x567, 2, 0x567, 3, 300, 0 };
static s32 ambientConstructionHammer2[]     = { 3, 500, 1, 0x568, 2, 0x568, 0 };
static s32 ambientConstructionHammer1Fast[] = { 1, 0x567, 2, 0x567, 3, 100, 0 };
static s32 ambientConstructionHammer2Fast[] = { 3, 200, 1, 0x568, 4, 0x568, 0 };
static s32 ambientNeighborMower[]           = {
    3,  500, 1, 0x570, 3, 1000, 4,   0x570, 1,     0x571, 2,  0x571, 3, 500, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5,
    70, 100, 1, 0x56F, 5, 70,   100, 1,     0x56F, 5,     70, 100,   3, 200, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5,
    70, 100, 1, 0x56F, 5, 70,   100, 1,     0x56F, 5,     70, 100,   3, 200, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5, 70, 100, 1, 0x56F, 5,
    70, 100, 1, 0x56F, 5, 70,   100, 1,     0x56F, 5,     70, 100,   0,
};
static s32 ambientNightHowling[] = { 5, 1000, 1500, 1, 0x577, 2, 0x577, 5, 500, 1000, 0, 0 };
static s32 ambientNightCricket[] = { 5, 100, 500, 1, 0x578, 5, 500, 1500, 4, 0x578, 5, 500, 1000, 0 };
static s32 ambientNatureBirds1[] = { 0x56A, 0x56B, 0x56C, 0x56D, 0x56E };
static s32 ambientNatureBirds2[] = { 0x572, 0x573, 0x574, 0x575, 0x576 };

// NONMATCHING: the Start loops' base and cursor registers differ.
extern "C" s32 CmdSetAmbientSound(s32 cmd, s32 count, s32* args)
{
	switch (args[0]) {
	case 0:
		if (count >= 2) {
			if (args[1] != 0) {
				ambient.mPaused = 1;
				if (IsWiiSfxPlaying(&gGame.mSound, 0x570)) {
					StopWiiSfx(&gGame.mSound, 0x570, 0.0f);
				}
			} else {
				ambient.mPaused = 0;
			}
		} else {
			ambient.mPaused = 1;
		}
		break;
	case 1:
		LoadWiiSoundBankByName(&gGame.mSound, "sfx_uraniwa_ambient1.ssm");
		ambient.Start(ambientConstructionHammer1);
		ambient.Start(ambientConstructionHammer2);
		ambient.Start(ambientConstructionNoko);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient.mBirdTimer      = rand() % 600 + 600;
		ambient.mBirdSounds     = ambientNatureBirds1;
		ambient.mBirdSoundCount = 5;
		break;
	case 2:
		LoadWiiSoundBankByName(&gGame.mSound, "sfx_uraniwa_ambient1.ssm");
		ambient.Start(ambientConstructionHammer1Fast);
		ambient.Start(ambientConstructionHammer2Fast);
		ambient.Start(ambientConstructionNoko);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient.mBirdTimer      = rand() % 600 + 600;
		ambient.mBirdSounds     = ambientNatureBirds1;
		ambient.mBirdSoundCount = 5;
		break;
	case 3:
		LoadWiiSoundBankByName(&gGame.mSound, "sfx_uraniwa_ambient2.ssm");
		ambient.Start(ambientNeighborMower);
		ambient.Start(ambientTrafficCarLr);
		ambient.Start(ambientTrafficCarRl);
		ambient.Start(ambientTrafficDump);
		ambient.mBirdTimer      = rand() % 600 + 600;
		ambient.mBirdSounds     = ambientNatureBirds2;
		ambient.mBirdSoundCount = 5;
		break;
	case 4:
		LoadWiiSoundBankByName(&gGame.mSound, "sfx_uraniwa_ambient3.ssm");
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
