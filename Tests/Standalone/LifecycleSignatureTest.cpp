// Standalone test. Compile with Source and ThirdParty includes and link the package's AngelScript VM.
#include <AngelScriptPlugin/Runtime/AsLifecycle.h>
#include <cstdio>

int main()
{
  using plAngelScriptLifecycle::Signature;
  auto* pEngine = asCreateScriptEngine();
  if (pEngine == nullptr)
    return 1;

  if (pEngine->RegisterObjectType("plTime", sizeof(double), asOBJ_VALUE | asOBJ_POD | asOBJ_APP_PRIMITIVE) < 0)
    return 1;

  const char* szCode = R"(
    class Simple { void Initialize() {} void Update() {} }
    class Timed { void Update(plTime delta) {} }
    class ByReference { void Update(const plTime &in delta) {} }
    class Inherited : Timed {}
    class Early { void Initialize(int value) {} }
    class WrongTime { void Update(float delta) {} }
    class Output { void Update(plTime &out delta) {} }
    class TooMany { void Update(plTime delta, int value) {} }
    class ReturnsValue { bool OnActivated() { return true; } }
    class Overloaded { void Update() {} void Update(plTime delta) {} }
    class Helper { void Other(int parameter) {} }
  )";
  auto* pModule = pEngine->GetModule("test", asGM_ALWAYS_CREATE);
  if (pModule->AddScriptSection("methods", szCode) < 0 || pModule->Build() < 0)
    return 1;

  struct Case
  {
    const char* m_szClass;
    const char* m_szHook;
    Signature m_Expected;
  };
  const Case cases[] = {
    {"Simple", "Initialize", Signature::Valid},
    {"Simple", "Update", Signature::Valid},
    {"Timed", "Update", Signature::Valid},
    {"ByReference", "Update", Signature::Valid},
    {"Inherited", "Update", Signature::Valid},
    {"Early", "Initialize", Signature::Invalid},
    {"WrongTime", "Update", Signature::Invalid},
    {"Output", "Update", Signature::Invalid},
    {"TooMany", "Update", Signature::Invalid},
    {"ReturnsValue", "OnActivated", Signature::Invalid},
    {"Overloaded", "Update", Signature::Ambiguous},
    {"Helper", "Update", Signature::Valid},
  };

  int result = 0;
  for (const auto& test : cases)
  {
    const auto* pType = pModule->GetTypeInfoByName(test.m_szClass);
    const bool bUpdate = std::strcmp(test.m_szHook, "Update") == 0;
    if (pType == nullptr || plAngelScriptLifecycle::Check(*pType, test.m_szHook, bUpdate) != test.m_Expected)
    {
      std::fprintf(stderr, "Unexpected lifecycle result for %s::%s\n", test.m_szClass, test.m_szHook);
      result = 1;
    }
  }
  pEngine->ShutDownAndRelease();
  return result;
}
