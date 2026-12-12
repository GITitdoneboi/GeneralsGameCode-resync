using System;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Diagnostics;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Drawing;

internal static class Installer {
    static readonly string Root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "OperationSalvageLauncher");
    static readonly string[] Required = {"Operation-Salvage-GUI.ps1","Operation-Salvage-Launcher.ps1","Operation-Salvage-Launcher.cmd","Find-ZeroHour.ps1","Original-Game-Repair.ps1","LauncherBackground.jpg","OperationSalvage.ico","LauncherInstaller.cs"};
    [STAThread]
    static int Main(string[] args) {
        Application.EnableVisualStyles();
        bool silent = Array.IndexOf(args, "--silent") >= 0;
        bool test = Array.IndexOf(args, "--test") >= 0;
        string staging = Path.Combine(Path.GetTempPath(), "OperationSalvage-Setup-" + Guid.NewGuid().ToString("N"));
        try {
            if (!silent && !test && MessageBox.Show("Install or update the Operation Salvage launcher for this Windows user? A desktop shortcut will be created. Saved games, downloaded builds and original Zero Hour files will be preserved.", "Operation Salvage Setup", MessageBoxButtons.OKCancel, MessageBoxIcon.Question) != DialogResult.OK) return 0;
            Directory.CreateDirectory(staging);
            string archive = Path.Combine(staging,"payload.zip");
            using (Stream input = Assembly.GetExecutingAssembly().GetManifestResourceStream("LauncherPayload.zip")) {
                if(input == null) throw new InvalidOperationException("Installer payload missing.");
                using(FileStream output = File.Create(archive)) input.CopyTo(output);
            }
            string extracted=Path.Combine(staging,"files");
            ZipFile.ExtractToDirectory(archive,extracted);
            foreach(string name in Required) {
                if(!File.Exists(Path.Combine(extracted,name))) throw new InvalidDataException("Missing installer file: "+name);
            }
            if(test) return 0;
            Directory.CreateDirectory(Root);
            foreach(string name in Required) { string src=Path.Combine(extracted,name), dst=Path.Combine(Root,name); if(!File.Exists(dst) || !System.Linq.Enumerable.SequenceEqual(File.ReadAllBytes(src),File.ReadAllBytes(dst))) File.Copy(src,dst,true); }
            string desktop=Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            MakeShortcut(Path.Combine(desktop,"Operation Salvage.lnk"),false);
            string legacy=Path.Combine(desktop,"Operation Salvage - USA 5 LAN.lnk");
            if(File.Exists(legacy)) MakeShortcut(legacy,false);
            string repair=Path.Combine(desktop,"Operation Salvage - Repair.lnk");
            if(File.Exists(repair)) MakeShortcut(repair,true);
            string programs=Environment.GetFolderPath(Environment.SpecialFolder.Programs);
            if(Directory.Exists(programs)) MakeShortcut(Path.Combine(programs,"Operation Salvage.lnk"),false);
            if(!silent && MessageBox.Show("Operation Salvage is installed. Launch the game updater now?", "Setup complete",MessageBoxButtons.YesNo,MessageBoxIcon.Information)==DialogResult.Yes) {
                Process.Start(new ProcessStartInfo("powershell.exe",LaunchArgs(false)){UseShellExecute=true,WindowStyle=ProcessWindowStyle.Hidden,WorkingDirectory=Root});
            }
            return 0;
        } catch(Exception ex) {
            if(!silent && !test) MessageBox.Show(ex.Message,"Operation Salvage Setup failed",MessageBoxButtons.OK,MessageBoxIcon.Error);
            else File.WriteAllText(Path.Combine(Path.GetTempPath(),"OperationSalvage-Setup-error.txt"),ex.ToString());
            return 1;
        } finally {
            try { if(Directory.Exists(staging)) Directory.Delete(staging,true); } catch {}
        }
    }
    static string LaunchArgs(bool repair) {
        return "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -STA -File \""+Path.Combine(Root,"Operation-Salvage-GUI.ps1")+"\""+(repair?" -Repair":"");
    }
    static void MakeShortcut(string path,bool repair) {
        Type shellType=Type.GetTypeFromProgID("WScript.Shell");
        object shell=Activator.CreateInstance(shellType);
        object shortcut=null;
        try{
            shortcut=shellType.InvokeMember("CreateShortcut",BindingFlags.InvokeMethod,null,shell,new object[]{path});
            Type type=shortcut.GetType();
            Set(type,shortcut,"TargetPath",Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),"WindowsPowerShell","v1.0","powershell.exe"));
            Set(type,shortcut,"Arguments",LaunchArgs(repair));
            Set(type,shortcut,"WorkingDirectory",Root);
            Set(type,shortcut,"IconLocation",Path.Combine(Root,"OperationSalvage.ico")+",0");
            Set(type,shortcut,"Description","Operation Salvage - update, repair and play");
            type.InvokeMember("Save",BindingFlags.InvokeMethod,null,shortcut,null);
        } finally {if(shortcut!=null) Marshal.FinalReleaseComObject(shortcut);Marshal.FinalReleaseComObject(shell);}
    }
    static void Set(Type t,object o,string name,string value){t.InvokeMember(name,BindingFlags.SetProperty,null,o,new object[]{value});}
}

