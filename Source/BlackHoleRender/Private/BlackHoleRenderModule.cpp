#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ShaderCore.h"

/** Se carga en PostConfigInit: los global shaders deben registrarse antes de compilarse. */
class FBlackHoleRenderModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		AddShaderSourceDirectoryMapping(TEXT("/BlackHole"), FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
	}
};

IMPLEMENT_MODULE(FBlackHoleRenderModule, BlackHoleRender)
