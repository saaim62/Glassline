#include "GlasslineModule.h"

#include "Core/GlasslineGraphicsPresets.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogGlassline);

class FGlasslineGameModule final : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		UGlasslineGraphicsPresetLibrary::RegisterConsoleCommands();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FGlasslineGameModule, Glassline, "Glassline");
