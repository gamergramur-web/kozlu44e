#include <Windows.h>
#include <MinHook.h>
#include "source_sdk.hpp"

namespace
{
IVModelRender* g_modelRender = nullptr;
IClientEntityList* g_entityList = nullptr;
IVEngineClient* g_engine = nullptr;
IMaterialSystem* g_materialSystem = nullptr;

IMaterial* g_chamsMaterial = nullptr;

using DrawModelExecuteFn = void(__thiscall*)(
    IVModelRender*,
    IMatRenderContext*,
    const DrawModelState_t&,
    const ModelRenderInfo_t&,
    matrix3x4_t*
);

DrawModelExecuteFn g_originalDrawModelExecute = nullptr;

IMaterial* CreateFlatMaterial()
{
    auto* kv = new KeyValues("UnlitGeneric");
    kv->SetString("$basetexture", "vgui/white_additive");
    kv->SetInt("$model", 1);
    kv->SetInt("$flat", 1);
    kv->SetInt("$nocull", 1);
    kv->SetInt("$selfillum", 1);

    return g_materialSystem->CreateMaterial("flat_chams_material", kv);
}

void __fastcall HookDrawModelExecute(
    IVModelRender* self,
    void*,
    IMatRenderContext* context,
    const DrawModelState_t& state,
    const ModelRenderInfo_t& info,
    matrix3x4_t* bones)
{
    if (!g_originalDrawModelExecute || !g_chamsMaterial || !g_entityList || !g_engine)
        return;

    IClientEntity* entity = g_entityList->GetClientEntity(info.entity_index);
    IClientEntity* local = g_entityList->GetClientEntity(g_engine->GetLocalPlayer());

    if (!entity || !local || entity == local || entity->IsDormant() ||
        !entity->IsPlayer() || entity->GetTeamNum() == local->GetTeamNum())
    {
        g_originalDrawModelExecute(self, context, state, info, bones);
        return;
    }

    g_chamsMaterial->SetMaterialVarFlag(MATERIAL_VAR_IGNOREZ, true);
    g_chamsMaterial->ColorModulate(1.0f, 0.0f, 0.0f);
    self->ForcedMaterialOverride(g_chamsMaterial);
    g_originalDrawModelExecute(self, context, state, info, bones);

    g_chamsMaterial->SetMaterialVarFlag(MATERIAL_VAR_IGNOREZ, false);
    g_chamsMaterial->ColorModulate(0.0f, 1.0f, 0.0f);
    self->ForcedMaterialOverride(g_chamsMaterial);
    g_originalDrawModelExecute(self, context, state, info, bones);

    self->ForcedMaterialOverride(nullptr);
}

bool InstallChamsHook()
{
    if (!g_modelRender || !g_entityList || !g_engine || !g_materialSystem)
        return false;

    if (MH_Initialize() != MH_OK && MH_Initialize() != MH_ERROR_ALREADY_INITIALIZED)
        return false;

    g_chamsMaterial = CreateFlatMaterial();
    if (!g_chamsMaterial)
        return false;

    constexpr std::size_t drawModelExecuteIndex = 21;
    void* target = (*reinterpret_cast<void***>(g_modelRender))[drawModelExecuteIndex];

    if (MH_CreateHook(
            target,
            reinterpret_cast<void*>(&HookDrawModelExecute),
            reinterpret_cast<void**>(&g_originalDrawModelExecute)) != MH_OK)
        return false;

    return MH_EnableHook(target) == MH_OK;
}
}

bool InitializeChams(
IVModelRender* modelRender,
IClientEntityList* entityList,
IVEngineClient* engine,
IMaterialSystem* materialSystem)
{
g_modelRender = modelRender;
g_entityList = entityList;
g_engine = engine;
g_materialSystem = materialSystem;

return InstallChamsHook();
}