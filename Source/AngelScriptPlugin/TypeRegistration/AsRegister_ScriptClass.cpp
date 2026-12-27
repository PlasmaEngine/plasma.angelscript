#include <AngelScriptPlugin/AngelScriptPluginPCH.h>

#include <AngelScript/include/angelscript.h>
#include <AngelScriptPlugin/Runtime/AsEngineSingleton.h>
#include <AngelScriptPlugin/Runtime/AsInstance.h>
#include <AngelScriptPlugin/Runtime/AsScriptObject.h>
#include <Core/Scripting/ScriptComponent.h>

static plScriptComponent* GetAngelScriptOwnerComponent(asIScriptObject* pSelf)
{
  auto* pInstance = plAngelScriptObject::GetInstanceAndRelease(pSelf);
  return pInstance != nullptr ? pInstance->GetOwnerComponent() : nullptr;
}

static plGameObject* GetAngelScriptOwnerObject(asIScriptObject* pSelf)
{
  auto* pComponent = GetAngelScriptOwnerComponent(pSelf);
  return pComponent != nullptr ? pComponent->GetOwner() : nullptr;
}

static plWorld* GetAngelScriptOwnerWorld(asIScriptObject* pSelf)
{
  auto* pComponent = GetAngelScriptOwnerComponent(pSelf);
  return pComponent != nullptr ? pComponent->GetWorld() : nullptr;
}


void plAngelScriptEngineSingleton::Register_plAngelScriptClass()
{
  AS_CHECK(m_pEngine->RegisterInterface("plIAngelScriptClass"));

  AS_CHECK(m_pEngine->RegisterGlobalFunction("plGameObject@ GetScriptOwnerObject(plIAngelScriptClass@ self)", asFUNCTION(GetAngelScriptOwnerObject), asCALL_CDECL));
  AS_CHECK(m_pEngine->RegisterGlobalFunction("plScriptComponent@ GetScriptOwnerComponent(plIAngelScriptClass@ self)", asFUNCTION(GetAngelScriptOwnerComponent), asCALL_CDECL));
  AS_CHECK(m_pEngine->RegisterGlobalFunction("plWorld@ GetScriptOwnerWorld(plIAngelScriptClass@ self)", asFUNCTION(GetAngelScriptOwnerWorld), asCALL_CDECL));

  const char* szClassCode = R"(
shared class plAngelScriptClass : plIAngelScriptClass
{
    plScriptComponent@ GetOwnerComponent()
    {
        return GetScriptOwnerComponent(@this);
    }

    plGameObject@ GetOwner()
    {
        return GetScriptOwnerObject(@this);
    }

    plWorld@ GetWorld()
    {
        return GetScriptOwnerWorld(@this);
    }

    void SetUpdateInterval(plTime interval)
    {
      GetScriptOwnerComponent(@this).UpdateInterval = interval;
    }
}
    )";

  if (SetModuleCode("Builtin_AngelScriptClass", szClassCode, false) == nullptr)
  {
    PL_REPORT_FAILURE("Failed to register plAngelScriptClass class");
  }

  AS_CHECK(m_pEngine->RegisterObjectMethod("plScriptComponent", "void BroadcastEventMsg(const plEventMessage& in msg)", asMETHOD(plScriptComponent, BroadcastEventMsg), asCALL_THISCALL));
}
