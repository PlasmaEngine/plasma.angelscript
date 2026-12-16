using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class AngelScriptModule : ModuleRules
{
    public AngelScriptModule(BuildContext context) : base(context)
    {
        Type = ModuleType.ThirdParty;
        ExportsSymbols = false;
        SourceDirectory = "ThirdParty/AngelScript_plasmabuild";

        PublicIncludePaths.Add("../AngelScript/include");
        PrivateIncludePaths.Add("../AngelScript/source");
        PublicDefinitions.Add("BUILDSYSTEM_ENABLE_ANGELSCRIPT_SUPPORT");
        PublicDefinitions.Add("ANGELSCRIPT_DLL_LIBRARY_IMPORT");

        PrivateDefinitions.Add("ANGELSCRIPT_EXPORT");

        // The native x64 call bridge is MASM, which every x64 MSVC toolchain assembles (Windows and the platforms built
        // the same way); Apple arm64 and Android arm64 assemble their own call bridges with clang.
        if (PlasmaBuildAngelScript.UsesNativeCallBridge(context) || PlasmaBuildAngelScript.UsesAppleArm64CallBridge(context) ||
            PlasmaBuildAngelScript.UsesAndroidArm64CallBridge(context))
        {
            AdditionalLinkerFlags.Add($"\"{PlasmaBuildAngelScript.GetNativeCallObjectPath(context)}\"");
        }

        if (context.Platform == TargetPlatform.Android)
        {
            PlasmaPackageSdk.ConfigureAndroid(this, context);
        }

        CppStandard = CppStandard.Cpp20;
        UseUnityBuild = false;
        TreatWarningsAsErrors = false;
    }
}

public static class PlasmaBuildAngelScript
{
    private const string NativeCallSourceRelativePath = "ThirdParty/AngelScript/source/as_callfunc_x64_msvc_asm.asm";

    private const string AppleArm64CallSourceRelativePath = "ThirdParty/AngelScript/source/as_callfunc_arm64_xcode.S";

    private const string AndroidArm64CallSourceRelativePath = "ThirdParty/AngelScript/source/as_callfunc_arm64_gcc.S";

    public static string GetNativeCallObjectPath(BuildContext context)
    {
        var objectName = UsesAppleArm64CallBridge(context) ? "as_callfunc_arm64_xcode.o"
                         : UsesAndroidArm64CallBridge(context) ? "as_callfunc_arm64_gcc.o"
                                                               : "as_callfunc_x64_msvc_asm.obj";
        return Path.Combine(context.ProjectRoot, "Intermediate", $"{context.Platform}_{context.Configuration}", "AngelScriptModule", objectName);
    }

    /// \brief Whether the build links the Apple arm64 call bridge (as_callfunc_arm64_xcode.S), which as_callfunc_arm64.cpp
    /// calls into. Linux x64 needs no assembler step: as_callfunc_x64_gcc.cpp is inline assembly.
    public static bool UsesAppleArm64CallBridge(BuildContext context)
    {
        return context.Platform == TargetPlatform.Mac;
    }

    /// \brief Whether the build links the GNU-assembler arm64 call bridge (as_callfunc_arm64_gcc.S): Android on arm64.
    public static bool UsesAndroidArm64CallBridge(BuildContext context)
    {
        return context.Platform == TargetPlatform.Android && context.Architecture == TargetArchitecture.ARM64;
    }

    /// \brief Whether the build links the MASM x64 call bridge (as_callfunc_x64_msvc_asm.asm).
    public static bool UsesNativeCallBridge(BuildContext context)
    {
        return PlasmaPackageSdk.UsesMsvcToolchain(context) && context.Architecture != TargetArchitecture.X86 && context.Architecture != TargetArchitecture.ARM64;
    }

    public static void AddNativeCallAssemblerStep(TargetRules rules, BuildContext context)
    {
        var outputPath = GetNativeCallObjectPath(context);

        if (UsesNativeCallBridge(context))
        {
            var sourcePath = Path.Combine(context.ProjectRoot, NativeCallSourceRelativePath);
            AddAssemblerStep(rules, context, "Assemble AngelScript native x64 call bridge", outputPath,
                $"{Quote(FindMsvcExecutableForRules("ml64.exe"))} /nologo /c /Fo{Quote(outputPath)} {Quote(sourcePath)}");
        }
        else if (UsesAppleArm64CallBridge(context))
        {
            var sourcePath = Path.Combine(context.ProjectRoot, AppleArm64CallSourceRelativePath);
            AddAssemblerStep(rules, context, "Assemble AngelScript native arm64 call bridge", outputPath,
                $"xcrun clang -arch arm64 -c -o {Quote(outputPath)} {Quote(sourcePath)}");
        }
        else if (UsesAndroidArm64CallBridge(context))
        {
            var sourcePath = Path.Combine(context.ProjectRoot, AndroidArm64CallSourceRelativePath);
            var targetTriple = $"{PlasmaPackageSdk.AndroidTargetTriple(context)}{PlasmaPackageSdk.AndroidApiLevel}";
            AddAssemblerStep(rules, context, "Assemble AngelScript native arm64 call bridge", outputPath,
                $"{Quote(FindNdkClang())} --target={targetTriple} -fPIC -c -o {Quote(outputPath)} {Quote(sourcePath)}");
        }
    }

    private static void AddAssemblerStep(TargetRules rules, BuildContext context, string description, string outputPath,
        string command)
    {
        var outputDirectory = Path.GetDirectoryName(outputPath);
        if (!string.IsNullOrWhiteSpace(outputDirectory))
        {
            Directory.CreateDirectory(outputDirectory);
        }

        if (rules.PreBuildSteps.Any(step => step.Outputs.Contains(outputPath, StringComparer.OrdinalIgnoreCase)))
        {
            return;
        }

        rules.PreBuildSteps.Add(new BuildStep
        {
            Description = description,
            Command = command,
            WorkingDirectory = context.ProjectRoot,
            Outputs = { outputPath }
        });
    }

    /// \brief The NDK's clang, from ANDROID_NDK_HOME / ANDROID_NDK_ROOT or the newest NDK under the Android SDK.
    private static string FindNdkClang()
    {
        var hostTag = OperatingSystem.IsWindows() ? "windows-x86_64" : OperatingSystem.IsMacOS() ? "darwin-x86_64" : "linux-x86_64";
        var executableName = OperatingSystem.IsWindows() ? "clang.exe" : "clang";

        foreach (var ndkRoot in EnumerateNdkRoots())
        {
            var candidate = Path.Combine(ndkRoot, "toolchains", "llvm", "prebuilt", hostTag, "bin", executableName);
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        return executableName;
    }

    private static IEnumerable<string> EnumerateNdkRoots()
    {
        foreach (var variable in new[] { "ANDROID_NDK_HOME", "ANDROID_NDK_ROOT", "ANDROID_NDK" })
        {
            var ndkRoot = Environment.GetEnvironmentVariable(variable);
            if (!string.IsNullOrWhiteSpace(ndkRoot))
            {
                yield return ndkRoot;
            }
        }

        foreach (var variable in new[] { "ANDROID_HOME", "ANDROID_SDK_ROOT" })
        {
            var sdkRoot = Environment.GetEnvironmentVariable(variable);
            var ndkDirectory = string.IsNullOrWhiteSpace(sdkRoot) ? null : Path.Combine(sdkRoot, "ndk");
            if (ndkDirectory == null || !Directory.Exists(ndkDirectory))
            {
                continue;
            }

            foreach (var versionDir in Directory.EnumerateDirectories(ndkDirectory).OrderByDescending(Path.GetFileName))
            {
                yield return versionDir;
            }
        }
    }

    private static string FindMsvcExecutableForRules(string executableName)
    {
        var vcToolsInstallDir = Environment.GetEnvironmentVariable("VCToolsInstallDir");
        if (!string.IsNullOrWhiteSpace(vcToolsInstallDir))
        {
            var candidate = Path.Combine(vcToolsInstallDir, "bin", "Hostx64", "x64", executableName);
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        var pathValue = Environment.GetEnvironmentVariable("PATH") ?? string.Empty;

        foreach (var pathEntry in pathValue.Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries))
        {
            var candidate = Path.Combine(pathEntry.Trim('"'), executableName);
            if (File.Exists(candidate) && candidate.Contains(Path.Combine("VC", "Tools", "MSVC"), StringComparison.OrdinalIgnoreCase))
            {
                return candidate;
            }
        }

        foreach (var pathEntry in pathValue.Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries))
        {
            var candidate = Path.Combine(pathEntry.Trim('"'), executableName);
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        foreach (var visualStudioRoot in EnumerateVisualStudioRoots())
        {
            var vcToolsRoot = Path.Combine(visualStudioRoot, "VC", "Tools", "MSVC");
            if (!Directory.Exists(vcToolsRoot))
            {
                continue;
            }

            foreach (var versionDir in Directory.EnumerateDirectories(vcToolsRoot).OrderByDescending(Path.GetFileName))
            {
                var candidate = Path.Combine(versionDir, "bin", "Hostx64", "x64", executableName);
                if (File.Exists(candidate))
                {
                    return candidate;
                }
            }
        }

        return executableName;
    }

    private static string[] EnumerateVisualStudioRoots()
    {
        var roots = new[]
        {
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86)
        };

        return roots
            .Where(root => !string.IsNullOrWhiteSpace(root))
            .Select(root => Path.Combine(root, "Microsoft Visual Studio"))
            .Where(Directory.Exists)
            .SelectMany(root => Directory.EnumerateDirectories(root).SelectMany(Directory.EnumerateDirectories))
            .ToArray();
    }

    private static string Quote(string path)
    {
        return $"\"{path}\"";
    }
}
