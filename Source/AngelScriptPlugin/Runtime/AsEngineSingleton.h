#pragma once

#include <AngelScriptPlugin/AngelScriptPluginDLL.h>
#include <Core/Scripting/Bindings/ScriptBindingRegistry.h>
#include <Core/Scripting/ScriptDiagnostic.h>
#include <Foundation/Containers/HashTable.h>
#include <Foundation/Containers/Map.h>
#include <Foundation/Containers/Set.h>
#include <Foundation/Configuration/Singleton.h>
#include <Foundation/Memory/CommonAllocators.h>
#include <Foundation/Reflection/Reflection.h>
#include <Foundation/Types/UniquePtr.h>

class asIScriptEngine;
class asIScriptModule;
class asIStringFactory;
struct asSMessageInfo;
class plAsStringFactory;
class plAngelScriptInstance;

using plAsAllocatorType = plHeapAllocator;

#if PL_ENABLED(PL_COMPILE_FOR_DEVELOPMENT)
constexpr plAllocatorTrackingMode plAsAllocatorTracking = plAllocatorTrackingMode::AllocationStats;
#else
constexpr plAllocatorTrackingMode plAsAllocatorTracking = plAllocatorTrackingMode::Nothing;
#endif

class PL_ANGELSCRIPTPLUGIN_DLL plAngelScriptEngineSingleton
{
  PL_DECLARE_SINGLETON(plAngelScriptEngineSingleton);

public:
  static plResult PreprocessCode(plStringView sRefFilePath, plStringView sCode, plStringBuilder* out_pProcessedCode, plSet<plString>* out_pDependencies);
  static void FindCorrectSectionAndLine(const plDynamicArray<plStringView>& lines, plInt32& ref_iLine, plStringView& ref_sSection);

public:
  plAngelScriptEngineSingleton();
  ~plAngelScriptEngineSingleton();

  /// The engine starts with the high-level systems. A headless tool (EditorProcessor) never starts those, so it
  /// creates the engine here instead; core shutdown deletes it again.
  static plAngelScriptEngineSingleton* GetOrCreate();

  asIScriptEngine* GetEngine() const { return m_pEngine; }

  asIScriptModule* SetModuleCode(plStringView sModuleName, plStringView sCode, bool bAddExternalSection);
  asIScriptModule* CompileModule(plStringView sModuleName, plStringView sMainClass, plStringView sRefFilePath, plStringView sCode, plStringBuilder* out_pProcessedCode, plSet<plString>* out_pDependencies);
  plResult ValidateModule(asIScriptModule* pModule) const;
  plResult ValidateScriptClass(asIScriptModule* pModule, plStringView sMainClass) const;

  const plSet<plString>& GetNotRegistered() const { return m_NotRegistered; }

  /// \name Diagnostics
  ///@{

  /// \brief While set on a thread, compiler and pre-processor messages of that thread are also collected here.
  static void SetDiagnosticCollector(plDynamicArray<plScriptDiagnostic>* pCollector);
  static plDynamicArray<plScriptDiagnostic>* GetDiagnosticCollector();

  /// \brief Remembers the pre-processed code of a module, so rows of its "Main" section map back to the original files.
  void RegisterSourceMap(const asIScriptModule* pModule, plStringView sProcessedCode);
  void UnregisterSourceMap(const asIScriptModule* pModule);

  /// \brief Maps a row of a module's "Main" section to the original file and line. Fails for unknown modules.
  plResult MapLocation(const asIScriptModule* pModule, plInt32 iRow, plStringView& out_sFile, plInt32& out_iLine) const;

  /// \brief Remembers the field renames of a module's source: `/// @was OldName` above a field declaration.
  void RegisterFormerNames(const asIScriptModule* pModule, plStringView sCode);

  /// \brief The current name of a field that was renamed from sOldName, or empty.
  plStringView FindRenamedField(const asIScriptModule* pModule, plStringView sOldName) const;

  ///@}

  /// \name Instances, for the debugger
  ///@{
  void AddInstance(plAngelScriptInstance* pInstance);
  void RemoveInstance(plAngelScriptInstance* pInstance);
  const plSet<plAngelScriptInstance*>& GetInstances() const { return m_Instances; }
  ///@}

private:
  struct SourceMap
  {
    plString m_sCode;
    plDynamicArray<plString> m_Files;  ///< distinct original files
    plDynamicArray<plUInt16> m_RowFile; ///< per row of the code, index into m_Files
    plDynamicArray<plInt32> m_RowLine;  ///< per row of the code, the line in that file
    plHashTable<plString, plString> m_Renames; ///< a field's former name to its current one
  };

  plMap<const asIScriptModule*, plUniquePtr<SourceMap>> m_SourceMaps;
  mutable plMutex m_SourceMapMutex;
  plSet<plAngelScriptInstance*> m_Instances;
  plUniquePtr<class plAngelScriptDebugBackend> m_pDebugBackend;

private:
  void AddForbiddenType(const char* szTypeName);
  bool IsTypeForbidden(const asITypeInfo* pType) const;

  void CompilerMessageCallback(const asSMessageInfo* msg);
  void ExceptionCallback(asIScriptContext* pContext);

  void RegisterStandardTypes();
  void Register_RTTI();
  void Register_Vec2();
  void Register_Vec3();
  void Register_Vec4();
  void Register_Angle();
  void Register_Quat();
  void Register_Transform();
  void Register_GameObject();
  void Register_Time();
  void Register_Mat3();
  void Register_Mat4();
  void Register_World();
  void Register_Clock();
  void Register_String();
  void Register_StringView();
  void Register_StringBuilder();
  void Register_TempHashedString();
  void Register_HashedString();
  void Register_Color();
  void Register_ColorGammaUB();
  void Register_Random();
  void Register_Math();
  void Register_Spatial();

  void Register_plAngelScriptClass();
  void Register_GlobalReflectedFunctions();
  void Register_ReflectedType(const plRTTI* pBaseType, bool bCreatable);
  void Register_ReflectedTypes();
  void RegisterTypeFunctions(const char* szTypeName, const plRTTI* pRtti, bool bIsInherited);
  void RegisterSingleGenericFunction(const char* szFuncName, const char* szTypeName, const plAbstractFunctionProperty* const pFunc, const plScriptableFunctionAttribute* pFuncAttr, bool bIsInherited, const plRTTI* pReturnType);
  void RegisterGenericFunction(const char* szTypeName, const plAbstractFunctionProperty* const pFunc, const plScriptableFunctionAttribute* pFuncAttr, bool bIsInherited);
  bool AppendType(plStringBuilder& decl, const plRTTI* pRtti, const plScriptableFunctionAttribute* pFuncAttr, plUInt32 uiArg);
  bool AppendFuncArgs(plStringBuilder& decl, const plAbstractFunctionProperty* pFunc, const plScriptableFunctionAttribute* pFuncAttr, plUInt32 uiArg);
  void Register_ExtraComponentFuncs();


  template <typename T>
  void RegisterPodValueType(asUINT additonalFlags = 0)
  {
    const plRTTI* pRtti = plGetStaticRTTI<T>();
    int typeId = m_pEngine->RegisterObjectType(pRtti->GetTypeName().GetStartPointer(), sizeof(T), asOBJ_VALUE | asOBJ_POD | asGetTypeTraits<T>() | additonalFlags);
    AS_CHECK(typeId);

    m_pEngine->GetTypeInfoById(typeId)->SetUserData((void*)pRtti, plAsUserData::RttiPtr);
  }

  template <typename T>
  void RegisterNonPodValueType()
  {
    const plRTTI* pRtti = plGetStaticRTTI<T>();
    int typeId = m_pEngine->RegisterObjectType(pRtti->GetTypeName().GetStartPointer(), sizeof(T), asOBJ_VALUE | asGetTypeTraits<T>());
    AS_CHECK(typeId);

    m_pEngine->GetTypeInfoById(typeId)->SetUserData((void*)pRtti, plAsUserData::RttiPtr);
  }

  template <typename T>
  void RegisterRefType()
  {
    const plRTTI* pRtti = plGetStaticRTTI<T>();
    int typeId = m_pEngine->RegisterObjectType(pRtti->GetTypeName().GetStartPointer(), 0, asOBJ_REF | asOBJ_NOCOUNT);
    AS_CHECK(typeId);

    m_pEngine->GetTypeInfoById(typeId)->SetUserData((void*)pRtti, plAsUserData::RttiPtr);

    AddForbiddenType(pRtti->GetTypeName().GetStartPointer());

    m_WhitelistedRefTypes.Insert(pRtti->GetTypeName());
  }

  asIScriptEngine* m_pEngine = nullptr;

  plSet<plString> m_WhitelistedRefTypes;

  plHybridArray<const asITypeInfo*, 16> m_ForbiddenTypes;

  plAsStringFactory* m_pStringFactory = nullptr;

  plSet<plString> m_NotRegistered;

  plScriptBindingSnapshot m_BindingSnapshot;

  plMutex m_CompilerMutex;
  plStringView m_sCodeInCompilation;
};
