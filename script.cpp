#include "script.h"

namespace petters
{
	namespace constants
	{
		const int kControlIdInputTalk = 46; // 46

		const char* kFemalePettingAnimDict = "anim@scripted@player@fix_chop_petting@heeled@";
		const char* kMalePettingAnimDict = "anim@scripted@player@fix_chop_petting@male@";

		const char* kPettingAnimClip = "petting";
		const char* kPettingFacialAnimClip = "petting_facial";

		const int kForcePlayAnimFlag = 131072;
		const int kNotInterruptableAnimFlag = 8;
	}
}

const char* GetAnimDictName(Ped playerPed)
{
	if (PED::IS_PED_MALE(playerPed))
	{
		return petters::constants::kMalePettingAnimDict;
	}

	return petters::constants::kFemalePettingAnimDict;
}

void Update()
{
	auto playerPed = PLAYER::GET_PLAYER_PED(PLAYER::GET_PLAYER_INDEX());

	static bool bPendingAnim = false;
	static unsigned long long nbTicksWaited = 0;
	const unsigned long long kTicksToWait = 10;

	if (bPendingAnim)
	{
		nbTicksWaited++;

		if (kTicksToWait <= nbTicksWaited)
		{
			AI::CLEAR_PED_TASKS_IMMEDIATELY(playerPed);
			const char* animDict = GetAnimDictName(playerPed);
			PED::PLAY_FACIAL_ANIM(playerPed, const_cast<char*>(petters::constants::kPettingFacialAnimClip), const_cast<char*>(animDict));
			const int flags = petters::constants::kForcePlayAnimFlag | petters::constants::kNotInterruptableAnimFlag;
			AI::TASK_PLAY_ANIM(playerPed, const_cast<char*>(animDict), const_cast<char*>(petters::constants::kPettingAnimClip), 8.f, -1.f, -1, flags, 0.f, true, true, true);
			PED::SET_PED_KEEP_TASK(playerPed, true);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(playerPed, true);

			nbTicksWaited = 0;
			bPendingAnim = false;
		}
	}

	if (ENTITY::DOES_ENTITY_EXIST(playerPed))
	{
		const char* animDict = GetAnimDictName(playerPed);
		bool isAnimLoaded = STREAMING::HAS_ANIM_DICT_LOADED(const_cast<char*>(animDict));
		if (!isAnimLoaded)
		{
			STREAMING::REQUEST_ANIM_DICT(const_cast<char*>(animDict));
		}
		else 
		{
			if (CONTROLS::IS_CONTROL_JUST_RELEASED(0, petters::constants::kControlIdInputTalk))
			{
				//AI::CLEAR_PED_TASKS(playerPed);
				CONTROLS::DISABLE_CONTROL_ACTION(0, petters::constants::kControlIdInputTalk, true);

				bPendingAnim = true;
			}
		}
	}
}

void main()
{
	while (true)
	{
		Update();

		WAIT(0);
	}
}

void ScriptMain()
{
	main();
}