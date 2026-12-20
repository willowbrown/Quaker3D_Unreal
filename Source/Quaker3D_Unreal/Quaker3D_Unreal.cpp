#include "Modules/ModuleManager.h"
#include "Misc/NetworkVersion.h"

// Unreal normally refuses a connection between two different engine builds (a Mac server built with 5.5 and a Windows client built with 5.9).
// The game uses its own fixed network version instead, so builds of this game from different engine versions can connect.
// Replication is still the engine's, so mixing versions is a best effort: if something misbehaves, build every machine with the same engine.
static constexpr uint32 GQ3NetVersion = 0x51334401;
static uint32 Q3LocalNetVersion() { return GQ3NetVersion; }
static bool Q3NetCompatible(uint32 Local, uint32 Remote) { return Local == Remote; }

class FQ3Module : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FNetworkVersion::GetLocalNetworkVersionOverride.BindStatic(&Q3LocalNetVersion);
		FNetworkVersion::IsNetworkCompatibleOverride.BindStatic(&Q3NetCompatible);
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FQ3Module, Quaker3D_Unreal, "Quaker3D_Unreal");
