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

		const float kIdealDistanceFromDog = 1.5f;
		const float kIdealSpotPlayerWarpDistance = kIdealDistanceFromDog * 0.2f;
		const float kStartAnimDistanceFromDog = 0.65f;
		const float kStartAnimRightOffset = 0.0085f;

		const int kDogHeadingTimeout = 4500;

		/// <summary>
		/// Tolerance from the target forward vec dot product.
		/// </summary>
		const float kDotProductTolerance = 0.1f;

		/// <summary>
		/// Target product between the player's and the dog's forward vectors
		/// </summary>
		const float kTargetFwdVecDot = -1.f;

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
			//"a_c_westy"
		};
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

	namespace types
	{
		struct Vec3
		{
			float x = 0.f, y = 0.f, z = 0.f;

			Vec3 operator+(const Vec3& b) const
			{
				return Vec3{ b.x + this->x, b.y + this->y, b.z + this->z };
			}
			Vec3 operator*(const Vec3& b) const
			{
				return Vec3{ b.x * this->x, b.y * this->y, b.z * this->z };
			}
			Vec3 operator*(float scalar) const
			{
				return this->operator*({scalar, scalar, scalar});
			}
			Vec3 operator/(float scalar) const
			{
				return this->operator*(1.f / scalar);
			}
			Vec3 operator-(const Vec3& b) const
			{
				return Vec3{ b.x - this->x, b.y - this->y, b.z - this->z };
			}
			float sqLength() const
			{
				return utility::square(this->x) + utility::square(this->y) + utility::square(this->z);
			}
			float length() const
			{
				return sqrtf(this->sqLength());
			}
			float dot(const Vec3& b) const
			{
				return this->x * b.x + this->y * b.y + this->z * b.z;
			}
			Vec3 cross(const Vec3& b) const
			{
				return
				{
					(this->y * b.z) - (this->z * b.y),
					(this->z * b.x) - (this->x * b.z),
					(this->x * b.y) - (this->y * b.x)
				};
			}
		};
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
#if ENABLE_DEBUG_CODE
	if (petters::globals::TestDoggoHandle != -1 && ENTITY::DOES_ENTITY_EXIST(petters::globals::TestDoggoHandle))
	{
		ENTITY::DELETE_ENTITY(&petters::globals::TestDoggoHandle);
		petters::globals::TestDoggoHandle = -1;
	}
#endif
}

void Init()
{
	const int nbDoggoModels = _countof(petters::constants::kDoggoModels);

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
			petters::types::Vec3 offset = { forwardVec.x, forwardVec.y, forwardVec.z };
			offset = offset * spawnDistance;

			petters::types::Vec3 spawnPos = { playerPos.x, playerPos.y, playerPos.z };
			spawnPos.x += offset.x;
			spawnPos.y += offset.y;
			spawnPos.z += offset.z;

			petters::globals::TestDoggoHandle = PED::CREATE_PED(0, petters::globals::TestDoggoModelHash, spawnPos.x, spawnPos.y, spawnPos.z, ENTITY::GET_ENTITY_HEADING(playerPed) + 180.f, false, false);
		}
	}
#endif
}

enum PettingState {
	PettingState_PendingInput,
	PettingState_MovingIn,
	PettingState_WaitingForAnim,
	PettingState_PlayingAnim
};

void Update()
{
	auto playerPed = PLAYER::GET_PLAYER_PED(PLAYER::GET_PLAYER_INDEX());

	// True if the player and dog are in place and can perform the anim
	//static bool bPendingAnim = false;

	// True if the player and dog are performing the walk tasks
	//static bool bIsSettingUpForAnim = false;

	static PettingState currentState = PettingState_PendingInput;

	static unsigned long long nbTicksWaited = 0;
	const unsigned long long kTicksToWait = 10;
	static Ped nearestDog = -1;

	static petters::types::Vec3 targetPos = {};
	static petters::types::Vec3 startAnimPos = {};
	petters::types::Vec3 playerPos = {};

	static Vector3 tempVec;
	static petters::types::Vec3 playerFwd = {};

	static float pettingTimeElapsed = 0.f;

	if (ENTITY::DOES_ENTITY_EXIST(playerPed))
	{
		if (currentState != PettingState_MovingIn && currentState != PettingState_WaitingForAnim)
		{
			nearestDog = FindNearestDog(playerPed);
		}
	}

	switch (currentState)
	{
	case PettingState_PendingInput:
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
					CONTROLS::DISABLE_CONTROL_ACTION(0, petters::constants::kControlIdInputTalk, true);

					if (nearestDog != -1)
					{
						currentState = PettingState_MovingIn;

						tempVec = ENTITY::GET_ENTITY_COORDS(playerPed, false);
						playerPos = { tempVec.x, tempVec.y, tempVec.z };
						tempVec = ENTITY::GET_ENTITY_COORDS(nearestDog, false);
						petters::types::Vec3 dogPos = { tempVec.x, tempVec.y, tempVec.z };

						petters::types::Vec3 toDog = dogPos - playerPos;
						petters::types::Vec3 playerDir = toDog / toDog.length();
						petters::types::Vec3 dogDir = playerDir * -1.f;

						targetPos = dogPos + (dogDir * petters::constants::kIdealDistanceFromDog * -1.f);
						startAnimPos = dogPos + (dogDir * petters::constants::kStartAnimDistanceFromDog * -1.f);

						// Order the dog to turn towards the player
						AI::TASK_ACHIEVE_HEADING(nearestDog, GAMEPLAY::GET_HEADING_FROM_VECTOR_2D(dogDir.x, dogDir.y) + 180.f, petters::constants::kDogHeadingTimeout);
						AI::TASK_GO_STRAIGHT_TO_COORD(playerPed, targetPos.x, targetPos.y, targetPos.z, 1.f, petters::constants::kDogHeadingTimeout, GAMEPLAY::GET_HEADING_FROM_VECTOR_2D(playerDir.x, playerDir.y) + 180.f, petters::constants::kIdealSpotPlayerWarpDistance);

						//bPendingAnim = true;
					}
				}
			}

			DoDebug(playerPed);
		}
		break;

	case PettingState_MovingIn:
		tempVec = ENTITY::GET_ENTITY_COORDS(playerPed, false);

		playerPos = { tempVec.x, tempVec.y, tempVec.z };
		if ((targetPos - playerPos).sqLength() <= petters::utility::square(petters::constants::kIdealSpotPlayerWarpDistance))
		{
			tempVec = ENTITY::GET_ENTITY_FORWARD_VECTOR(playerPed);
			playerFwd = { tempVec.x, tempVec.y, tempVec.z };
			tempVec = ENTITY::GET_ENTITY_FORWARD_VECTOR(nearestDog);
			petters::types::Vec3 dogFwd = { tempVec.x, tempVec.y, tempVec.z };

			float dot = playerFwd.dot(dogFwd);
			if (fabs(dot - petters::constants::kTargetFwdVecDot) <= petters::constants::kDotProductTolerance)
			{
				tempVec = ENTITY::GET_ENTITY_COORDS(nearestDog, false);
				startAnimPos = { tempVec.x, tempVec.y, tempVec.z };
				startAnimPos = startAnimPos + (dogFwd * petters::constants::kStartAnimDistanceFromDog);
				currentState = PettingState_WaitingForAnim;
			}
		}

		break;

	case PettingState_WaitingForAnim:
		nbTicksWaited++;

		if (kTicksToWait <= nbTicksWaited)
		{
			AI::CLEAR_PED_TASKS_IMMEDIATELY(playerPed);
			const char* animDict = GetAnimDictName(playerPed);
			PED::PLAY_FACIAL_ANIM(playerPed, const_cast<char*>(petters::constants::kPettingFacialAnimClip), const_cast<char*>(animDict));
			const int flags = petters::constants::kForcePlayAnimFlag | petters::constants::kNotInterruptableAnimFlag;
			//AI::TASK_PLAY_ANIM(playerPed, const_cast<char*>(animDict), const_cast<char*>(petters::constants::kPettingAnimClip), 8.f, -1.f, -1, flags, 0.f, true, true, true);
			Vector3 playerRot = ENTITY::GET_ENTITY_ROTATION(playerPed, 0);
			Vector3 dogRot = ENTITY::GET_ENTITY_ROTATION(nearestDog, 0);
			petters::types::Vec3 playerRightVec = playerFwd.cross({ 0.f, 0.f, 1.f });
			startAnimPos = startAnimPos + (playerRightVec * petters::constants::kStartAnimRightOffset);
			AI::TASK_PLAY_ANIM_ADVANCED(playerPed, const_cast<char*>(animDict), const_cast<char*>(petters::constants::kPettingAnimClip), startAnimPos.x, startAnimPos.y, startAnimPos.z, playerRot.x, playerRot.y, dogRot.z - 180.f, 8.f, -1.f, -1, flags, 0.f, true, true);
			PED::SET_PED_KEEP_TASK(playerPed, true);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(playerPed, true);

			AI::CLEAR_PED_TASKS_IMMEDIATELY(nearestDog);
			//PED::PLAY_FACIAL_ANIM(nearestDog, const_cast<char*>(petters::constants::kPettingFacialAnimClip), const_cast<char*>(animDict));
			AI::TASK_PLAY_ANIM(nearestDog, const_cast<char*>(animDict), const_cast<char*>(petters::constants::kDogPettedAnimClip), 8.f, -1.f, -1, flags, 0.f, true, true, true);
			PED::SET_PED_KEEP_TASK(nearestDog, true);
			PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(nearestDog, true);

			nbTicksWaited = 0;
			currentState = PettingState_PlayingAnim;
			pettingTimeElapsed = 0.f;
		}
		break;

	case PettingState_PlayingAnim:
		const float kPettingTimeoutSeconds = 4.5f;
		pettingTimeElapsed += GAMEPLAY::GET_FRAME_TIME();

		if (pettingTimeElapsed > kPettingTimeoutSeconds)
		{
			//AI::CLEAR_PED_TASKS(playerPed);
			//AI::CLEAR_PED_TASKS(nearestDog);
			currentState = PettingState_PendingInput;
		}

		break;
	}

	ProcessInfoPrompt(currentState == PettingState_PendingInput && nearestDog != 1 && ENTITY::DOES_ENTITY_EXIST(nearestDog));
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