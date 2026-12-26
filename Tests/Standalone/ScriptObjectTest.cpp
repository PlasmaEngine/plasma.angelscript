// Standalone test. Compile with the engine headers and link the package's AngelScript VM.
#include <AngelScriptPlugin/Runtime/AsScriptObject.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
  void Check(bool bPassed, int iLine)
  {
    if (!bPassed)
    {
      std::fprintf(stderr, "Script object check failed at line %d\n", iLine);
      std::exit(1);
    }
  }

  void AccessOwner(asIScriptObject* pSelf)
  {
    // The context is an opaque marker for the attached native instance in this VM-only test.
    void* pInstance = plAngelScriptObject::GetInstanceAndRelease(pSelf);
    if (pInstance != nullptr)
      Check(pInstance == asGetActiveContext(), __LINE__);
  }

  void Fail()
  {
    asGetActiveContext()->SetException("constructor failed");
  }

  void AbortConstruction()
  {
    asGetActiveContext()->Abort();
  }
} // namespace

int main()
{
  auto* pEngine = asCreateScriptEngine();
  Check(pEngine != nullptr, __LINE__);
  Check(pEngine->RegisterInterface("IScript") >= 0, __LINE__);
  Check(pEngine->RegisterGlobalFunction("void AccessOwner(IScript@ self)", asFUNCTION(AccessOwner), asCALL_CDECL) >= 0, __LINE__);
  Check(pEngine->RegisterGlobalFunction("void Fail()", asFUNCTION(Fail), asCALL_CDECL) >= 0, __LINE__);
  Check(pEngine->RegisterGlobalFunction("void AbortConstruction()", asFUNCTION(AbortConstruction), asCALL_CDECL) >= 0, __LINE__);

  const char* szScript = R"(
    class OnlyArgs { OnlyArgs(int x) {} }
    class Throws { Throws() { Fail(); } }
    class Aborted { Aborted() { AbortConstruction(); } }
    class Early : IScript { Early() { AccessOwner(@this); } }
    class Valid : IScript {
      Valid(int x) { Fail(); }
      Valid() {}
      void Initialize() { AccessOwner(@this); }
    }
  )";
  auto* pModule = pEngine->GetModule("test", asGM_ALWAYS_CREATE);
  Check(pModule->AddScriptSection("script", szScript) >= 0 && pModule->Build() >= 0, __LINE__);
  auto* pContext = pEngine->CreateContext();
  auto* pType = pModule->GetTypeInfoByName("Valid");
  Check(plAngelScriptObject::Create(nullptr, pType) == nullptr, __LINE__);
  Check(plAngelScriptObject::Create(pContext, nullptr) == nullptr, __LINE__);
  Check(plAngelScriptObject::Create(pContext, pModule->GetTypeInfoByName("OnlyArgs")) == nullptr, __LINE__);
  Check(plAngelScriptObject::Create(pContext, pModule->GetTypeInfoByName("Throws")) == nullptr, __LINE__);
  Check(pContext->GetState() == asEXECUTION_EXCEPTION && std::strcmp(pContext->GetExceptionString(), "constructor failed") == 0, __LINE__);
  Check(plAngelScriptObject::Create(pContext, pModule->GetTypeInfoByName("Aborted")) == nullptr, __LINE__);
  Check(pContext->GetState() == asEXECUTION_ABORTED, __LINE__);
  Check(plAngelScriptObject::Create(pContext, pModule->GetTypeInfoByName("Early")) == nullptr, __LINE__);
  Check(pContext->GetState() == asEXECUTION_EXCEPTION && std::strstr(pContext->GetExceptionString(), "Initialize") != nullptr, __LINE__);

  auto* pObject = plAngelScriptObject::Create(pContext, pType);
  Check(pObject != nullptr, __LINE__);
  auto* pDestroyed = pObject->GetWeakRefFlag();
  pDestroyed->AddRef();
  Check(pContext->Unprepare() >= 0 && !pDestroyed->Get(), __LINE__);
  pObject->SetUserData(pContext, plAsUserData::ScriptInstancePtr);
  auto* pInitialize = pType->GetMethodByName("Initialize");
  Check(pContext->Prepare(pInitialize) >= 0 && pContext->SetObject(pObject) >= 0, __LINE__);
  Check(pContext->Execute() == asEXECUTION_FINISHED, __LINE__);

  pObject->AddRef(); // an independent script handle survives component teardown
  plAngelScriptObject::DetachAndRelease(pObject);
  Check(pObject->GetUserData(plAsUserData::ScriptInstancePtr) == nullptr, __LINE__);
  Check(pContext->Prepare(pInitialize) >= 0 && pContext->SetObject(pObject) >= 0, __LINE__);
  Check(pContext->Execute() == asEXECUTION_EXCEPTION, __LINE__);
  pContext->Release();
  pObject->Release();
  Check(pDestroyed->Get(), __LINE__);
  pDestroyed->Release();
  pEngine->ShutDownAndRelease();
  return 0;
}
