#pragma once

#include <Foundation/Basics.h>
#include <AngelScript/include/angelscript.h>
#include <AngelScriptPlugin/AngelScriptPluginDLL.h>

class plAngelScriptInstance;

namespace plAngelScriptObject
{
  inline asIScriptFunction* GetDefaultFactory(const asITypeInfo* pType)
  {
    if (pType != nullptr)
    {
      for (asUINT i = 0; i < pType->GetFactoryCount(); ++i)
      {
        auto* pFactory = pType->GetFactoryByIndex(i);
        if (pFactory != nullptr && pFactory->GetParamCount() == 0)
          return pFactory;
      }
    }
    return nullptr;
  }

  /// Returns one owned reference. The context retains its own return value until it is prepared again.
  inline asIScriptObject* Create(asIScriptContext* pContext, const asITypeInfo* pType)
  {
    auto* pFactory = GetDefaultFactory(pType);
    if (pContext == nullptr || pFactory == nullptr || pContext->Prepare(pFactory) < 0)
      return nullptr;

    // Exceptions, suspension and abort are non-negative execution results too.
    if (pContext->Execute() != asEXECUTION_FINISHED)
      return nullptr;

    auto* pObject = static_cast<asIScriptObject*>(pContext->GetReturnObject());
    if (pObject != nullptr)
      pObject->AddRef();
    return pObject;
  }

  /// Consumes the handle passed to the native owner functions. Constructors, editor inspection
  /// and objects retained past component teardown have no attached script instance.
  inline plAngelScriptInstance* GetInstanceAndRelease(asIScriptObject* pSelf)
  {
    if (pSelf == nullptr)
      return nullptr;

    auto* pInstance = static_cast<plAngelScriptInstance*>(pSelf->GetUserData(plAsUserData::ScriptInstancePtr));
    pSelf->Release();
    if (pInstance == nullptr)
    {
      if (auto* pContext = asGetActiveContext())
        pContext->SetException("Script owner unavailable. Access the owner in Initialize() or later while the script is attached.");
    }
    return pInstance;
  }

  inline void DetachAndRelease(asIScriptObject* pObject)
  {
    pObject->SetUserData(nullptr, plAsUserData::ScriptInstancePtr);
    pObject->Release();
  }
} // namespace plAngelScriptObject
