#pragma once

#include <AngelScript/include/angelscript.h>
#include <cstring>

namespace plAngelScriptLifecycle
{
  enum class Signature
  {
    Valid,
    Ambiguous,
    Invalid
  };

  /// A missing hook is optional. GetMethodByName also returns null for overloads, which cannot be dispatched by name.
  inline Signature Check(const asITypeInfo& type, const char* szName, bool bAllowTime)
  {
    const asIScriptFunction* pFunction = nullptr;
    for (asUINT i = 0; i < type.GetMethodCount(); ++i)
    {
      const auto* pMethod = type.GetMethodByIndex(i);
      if (pMethod == nullptr || std::strcmp(pMethod->GetName(), szName) != 0)
        continue;
      if (pFunction != nullptr)
        return Signature::Ambiguous;
      pFunction = pMethod;
    }

    if (pFunction == nullptr)
      return Signature::Valid;
    if (pFunction->GetReturnTypeId() != asTYPEID_VOID)
      return Signature::Invalid;
    if (pFunction->GetParamCount() == 0)
      return Signature::Valid;
    if (!bAllowTime || pFunction->GetParamCount() != 1)
      return Signature::Invalid;

    int typeId = 0;
    asDWORD flags = 0;
    if (pFunction->GetParam(0, &typeId, &flags) < 0 || (flags & asTM_OUTREF) != 0 ||
        typeId != type.GetEngine()->GetTypeIdByDecl("plTime"))
      return Signature::Invalid;

    return Signature::Valid;
  }
} // namespace plAngelScriptLifecycle
