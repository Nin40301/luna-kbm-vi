// LUNA KBM VI PKG wrapper. Original wrapper code; package format work is
// performed by SvenGDK/LibProsperoPKG (GPL-3.0-or-later), pinned in docs.
using LibProsperoPkg;
using LibProsperoPkg.Content;
using LibProsperoPkg.PKG;

static string Arg(string[] args, int i, string name) =>
    i < args.Length ? args[i] : throw new ArgumentException($"missing {name}");

static void PrintReport(string label, ProsperoAcceptanceReport report)
{
    Console.WriteLine($"{label}: Accepted={report.Accepted}");
    foreach (var check in report.Checks)
        Console.WriteLine($"  {check.Status}: {check.Name}. {check.Detail}");
    if (!report.Accepted) throw new InvalidOperationException($"{label} failed");
}

try
{
    if (args.Length == 0) throw new ArgumentException("usage: build <staging> <pkg> | validate <pkg> <content-id> | extract <pkg> <dir> | inspect-source <staging>");
    string passcode = new string('0', 32);
    switch (args[0])
    {
        case "inspect-source":
        {
            string staging = Arg(args, 1, "staging");
            var ready = ProsperoLaunchReadiness.InspectAppRoot(staging);
            Console.WriteLine($"LaunchReadiness(source): IsLaunchReady={ready.IsLaunchReady}");
            foreach (string issue in ready.Issues) Console.WriteLine($"  issue: {issue}");
            if (!ready.IsLaunchReady) return 2;
            break;
        }
        case "build":
        {
            string staging = Arg(args, 1, "staging");
            string output = Arg(args, 2, "pkg");
            Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(output))!);
            var ready = ProsperoLaunchReadiness.InspectAppRoot(staging);
            Console.WriteLine($"LaunchReadiness(source): IsLaunchReady={ready.IsLaunchReady}");
            foreach (string issue in ready.Issues) Console.WriteLine($"  issue: {issue}");
            if (!ready.IsLaunchReady) return 2;
            var options = new ProsperoBuildOptions
            {
                SourceFolder = staging,
                OutputPath = output,
                Mode = ProsperoPackageMode.Homebrew,
                OutputFormat = ProsperoOutputFormat.DebugImage,
                Passcode = passcode,
                Compress = false,
            };
            ProsperoBuildResult result = ProsperoPackageBuilder.Build(options, Console.WriteLine);
            Console.WriteLine($"Built: {result.OutputPath}");
            foreach (string warning in result.Warnings) Console.WriteLine($"Warning: {warning}");
            if (result.Warnings.Count > 0) return 3;
            break;
        }
        case "validate":
        {
            string pkg = Arg(args, 1, "pkg");
            string contentId = Arg(args, 2, "content-id");
            PrintReport("Validate", ProsperoPkgValidator.Validate(pkg, contentId));
            PrintReport("VerifyChecksums", ProsperoPkgValidator.VerifyChecksums(pkg));
            ProsperoPkg info = ProsperoPkgReader.Read(pkg);
            Console.WriteLine($"Reader: Type={info.Type} ContentId={info.Header?.ContentId} Entries={info.Entries.Count} HasPlainImage={info.HasPlainImage} Length={info.Length}");
            foreach (var entry in info.Entries) Console.WriteLine($"  entry: {entry}");
            using var reader = ProsperoPackageReader.Open(pkg, ProsperoExtractionKey.FromPasscode(passcode));
            Console.WriteLine("Files:");
            foreach (var file in reader.Files) Console.WriteLine($"  {file.RelativePath} {file.Size}");
            var ready = ProsperoLaunchReadiness.InspectPackage(reader);
            Console.WriteLine($"LaunchReadiness(package): IsLaunchReady={ready.IsLaunchReady}");
            foreach (string issue in ready.Issues) Console.WriteLine($"  issue: {issue}");
            if (!ready.IsLaunchReady) return 2;
            break;
        }
        case "extract":
        {
            string pkg = Arg(args, 1, "pkg");
            string dir = Arg(args, 2, "dir");
            var info = ProsperoPackageExtractor.Inspect(pkg);
            Console.WriteLine($"ExtractorInspect: RequiresSuppliedKey={info.RequiresSuppliedKey}");
            if (info.RequiresSuppliedKey) return 2;
            Directory.CreateDirectory(dir);
            ProsperoPackageManifest manifest = ProsperoPackageExtractor.Extract(pkg, dir, passcode);
            Console.WriteLine($"ExtractedFileCount={manifest.ExtractedFileCount}");
            break;
        }
        default:
            throw new ArgumentException($"unknown command {args[0]}");
    }
    return 0;
}
catch (Exception ex)
{
    Console.Error.WriteLine($"ERROR: {ex.GetType().Name}: {ex.Message}");
    return 1;
}
