#include "script.h"
#include <fstream>
#include <string>

#define ENABLE_DEBUG_CODE 1

namespace petters
{
	namespace constants
	{
		const int kControlIdInputTalk = 46; // 46
		const int kControlIdSpawnTestDoggo = 23;

		const char* kFemalePettingAnimDict = "anim@scripted@player@fix_chop_petting@heeled@";
		const char* kMalePettingAnimDict = "anim@scripted@player@fix_chop_petting@male@";

		const char* kPettingAnimClip = "petting";
		const char* kPettingFacialAnimClip = "petting_facial";
		const char* kDogPettedAnimClip = "petting_chop";

		const int kForcePlayAnimFlag = 131072;
		const int kNotInterruptableAnimFlag = 8;

		const char* kTestDoggoModelName = "a_c_rottweiler_02";

		const int kAnimalPedType = 28;

		/// <summary>
		/// Taken from https://docs.fivem.net/docs/game-references/ped-models/#animals"
		/// </summary>
		const char* kDoggoModels[] = {
			"a_c_chop",
			"a_c_husky",
			"a_c_poodle",
			"a_c_pug",
			"a_c_retriever",
			"a_c_rottweiler",
			"a_c_rottweiler_02",
			"a_c_shepherd",
			"a_c_westy"
		};

		const char* kPetTheDogLabel = "S25T1_14_1_1";
	}

	namespace globals
	{
		static Ped TestDoggoHandle = -1;
		static Hash TestDoggoModelHash = -1;

		static Hash DoggoHashes[_countof(petters::constants::kDoggoModels)] = {};
	}

	namespace utility
	{
		static constexpr float square(float x)
		{
			return x * x;
		}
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

void DespawnTestDoggo()
{
	if (petters::globals::TestDoggoHandle != -1 && ENTITY::DOES_ENTITY_EXIST(petters::globals::TestDoggoHandle))
	{
		ENTITY::DELETE_ENTITY(&petters::globals::TestDoggoHandle);
		petters::globals::TestDoggoHandle = -1;
	}
}

void Init()
{
	const int nbDoggoModels = _countof(petters::constants::kDoggoModels);
	// TODO: remove the log file stuff
	/*std::ofstream logFile = std::ofstream("petters.log", std::ofstream::out | std::ofstream::trunc);

	if (logFile.good())
	{
		logFile << "Initialising " << std::to_string(nbDoggoModels) << " dog models.";
		logFile.close();
	}*/

	// Get dog model hashes
	for (int i = 0; i < nbDoggoModels; i++)
	{
		petters::globals::DoggoHashes[i] = GAMEPLAY::GET_HASH_KEY(const_cast<char*>(petters::constants::kDoggoModels[i]));
	}

	
}

bool IsDog(Ped ped)
{
	for (Hash dogHash : petters::globals::DoggoHashes)
	{
		if (PED::IS_PED_MODEL(ped, dogHash))
		{
			return true;
		}
	}

	return false;
}

Ped FindNearestDog(Ped playerPed)
{
	const int kMaxNearbyPeds = 100;

	static struct NearbyEntitiesResult {
		int size;
		int64_t entities[kMaxNearbyPeds];
	} sNearbyPeds = {};
	sNearbyPeds.size = kMaxNearbyPeds;

	int nbNearbyPeds = PED::GET_PED_NEARBY_PEDS(playerPed, reinterpret_cast<int*>(&sNearbyPeds), playerPed);

	Vector3 playerPos = ENTITY::GET_ENTITY_COORDS(playerPed, false);
	float nearestDogSqDist = std::numeric_limits<float>::infinity();

	constexpr float maxDogSqDist = petters::utility::square(1.75f);

	Ped nearestDog = -1;

	for (int i = 0; i < nbNearbyPeds; i++)
	{
		Ped nearbyPed = sNearbyPeds.entities[i];
		if (!PED::IS_PED_DEAD_OR_DYING(nearbyPed, false) && IsDog(nearbyPed))
		{
			Vector3 dogPos = ENTITY::GET_ENTITY_COORDS(nearbyPed, false);

			float sqDist = SYSTEM::VDIST2(dogPos.x, dogPos.y, dogPos.z, playerPos.x, playerPos.y, playerPos.z);

			// Not sure if the result from GET_PED_NEARBY_PEDS actually has the peds ordered by distance,
			// so we'll just check that we're actually getting the nearest one here
			if (sqDist < maxDogSqDist && sqDist < nearestDogSqDist)
			{
				nearestDogSqDist = sqDist;
				nearestDog = nearbyPed;
			}
		}
	}

	return nearestDog;
}

void ProcessInfoPrompt(bool display)
{
	//UI::REQUEST_ADDITIONAL_TEXT("s25t1au", 0);
	//UI::_REQUEST_ADDITIONAL_TEXT_2("s25t1au", 0);

	static bool bIsDisplaying = false;

	if (display != bIsDisplaying)
	{
		UI::CLEAR_ALL_HELP_MESSAGES();

		if (display)
		{
			UI::_SET_TEXT_COMPONENT_FORMAT("STRING");
			// TODO: this should be localised, but the pet-the-dog help string from Faber Work #1 is not in the s25t1au GXT,
			// which I guess means it's in the UGC mission JSON, so we'll hard-code English here...
			// I suppose I could just manually hard-code the strings for each language, but meh that's too much work
			UI::_ADD_TEXT_COMPONENT_STRING("Press ~INPUT_TALK~ to pet the dog.");
			//UI::_ADD_TEXT_COMPONENT_STRING(UI::_GET_LABEL_TEXT(const_cast<char*>(petters::constants::kPetTheDogLabel)));
			//UI::_0x17299B63C7683A2B(0xAFB0B8C7);
			UI::_DISPLAY_HELP_TEXT_FROM_STRING_LABEL(0, true, true, 0);
		}
	}

	bIsDisplaying = display;
}

void DoDebug(Ped playerPed)
{
#if ENABLE_DEBUG_CODE
	if (petters::globals::TestDoggoModelHash == -1)
	{
		petters::globals::TestDoggoModelHash = GAMEPLAY::GET_HASH_KEY(const_cast<char*>(petters::constants::kTestDoggoModelName));
	}

	if (!STREAMING::HAS_MODEL_LOADED(petters::globals::TestDoggoModelHash))
	{
		STREAMING::REQUEST_MODEL(petters::globals::TestDoggoModelHash);
	}
	else
	{
		if (CONTROLS::IS_CONTROL_JUST_RELEASED(0, petters::constants::kControlIdSpawnTestDoggo))
		{
			DespawnTestDoggo();

			CONTROLS::DISABLE_CONTROL_ACTION(0, petters::constants::kControlIdSpawnTestDoggo, true);

			Vector3 playerPos = ENTITY::GET_ENTITY_COORDS(playerPed, false);
			Vector3 forwardVec = ENTITY::GET_ENTITY_FORWARD_VECTOR(playerPed);

			const float spawnDistance = 4.f;
			Vector3 offset = forwardVec;
			offset.x = forwardVec.x * spawnDistance;
			offset.y = forwardVec.y * spawnDistance;
			offset.z = forwardVec.z * spawnDistance;

			Vector3 spawnPos = playerPos;
			spawnPos.x += offset.x;
			spawnPos.y += offset.y;
			spawnPos.z += offset.z;

			petters::globals::TestDoggoHandle = PED::CREATE_PED(0, petters::globals::TestDoggoModelHash, spawnPos.x, spawnPos.y, spawnPos.z, ENTITY::GET_ENTITY_HEADING(playerPed) + 180.f, false, false);
		}
	}
#endif
}

void Update()
{
	auto playerPed = PLAYER::GET_PLAYER_PED(PLAYER::GET_PLAYER_INDEX());

	static bool bPendingAnim = false;
	static unsigned long long nbTicksWaited = 0;
	const unsigned long long kTicksToWait = 10;
	static Ped nearestDog = -1;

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


			AI::CLEAR_PED_TASKS_IMMEDIATELY(nearestDog);
			//PED::PLAY_FACIAL_ANIM(nearestDog, const_cast<char*>(petters::constants::kPettingFacialAnimClip), const_cast<char*>(animDict));
			AI::TASK_PLAY_ANIM(nearestDog, const_cast<char*>(animDict), const_cast<char*>(petters::constants::kDogPettedAnimClip), 8.f, -1.f, -1, flags, 0.f, true, true, true);
			PED::SET_PED_KEEP_TASK(nearestDog, true);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(nearestDog, true);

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
			nearestDog = FindNearestDog(playerPed);

			if (CONTROLS::IS_CONTROL_JUST_RELEASED(0, petters::constants::kControlIdInputTalk))
			{
				CONTROLS::DISABLE_CONTROL_ACTION(0, petters::constants::kControlIdInputTalk, true);

				if (nearestDog != -1)
				{
					//AI::CLEAR_PED_TASKS(playerPed);

					bPendingAnim = true;
				}
			}
		}

		ProcessInfoPrompt(nearestDog != 1 && ENTITY::DOES_ENTITY_EXIST(nearestDog));

		DoDebug(playerPed);
	}
}

void main()
{
	Init();

	while (true)
	{
		Update();

		WAIT(0);
	}
}

void ScriptCleanup()
{
	UI::CLEAR_ALL_HELP_MESSAGES();
	DespawnTestDoggo();
}

void ScriptMain()
{
	main();
}