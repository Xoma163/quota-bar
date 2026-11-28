#include "uninstall.h"
#include "global_proxy.h"
#include "account.h"
#include "vault.h"
#include <wincrypt.h>
#include <string>

namespace uninstall {
namespace {
std::wstring encoded(const std::wstring& text) {
    DWORD size=0;
    auto bytes=reinterpret_cast<const BYTE*>(text.data());
    auto length=static_cast<DWORD>(text.size()*sizeof(wchar_t));
    constexpr DWORD flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
    if(!CryptBinaryToStringW(bytes,length,flags,nullptr,&size)) return {};
    std::wstring out(size,0);
    if(!CryptBinaryToStringW(bytes,length,flags,out.data(),&size)) return {};
    out.resize(size); return out;
}
bool launch(const std::wstring& exe,std::wstring args,PROCESS_INFORMATION& pi,HANDLE input=nullptr) {
    STARTUPINFOW si{sizeof si};
    if(input){si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=input;}
    auto command=L"\""+exe+L"\" "+args;
    return CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,input!=nullptr,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)!=FALSE;
}
bool logout(const std::wstring& exe) {
    SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
    HANDLE read=nullptr,write=nullptr;
    if(!CreatePipe(&read,&write,&sa,0)) return false;
    SetHandleInformation(write,HANDLE_FLAG_INHERIT,0);
    DWORD n=0; BYTE confirmed=1;
    bool ready=WriteFile(write,&confirmed,1,&n,nullptr) && n==1;
    CloseHandle(write);
    PROCESS_INFORMATION pi{};
    bool started=ready && launch(exe,L"--uninstall-logout-worker",pi,read);
    CloseHandle(read); if(!started) return false;
    DWORD result=1;
    if(WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess,&result);
    else { TerminateProcess(pi.hProcess,1); WaitForSingleObject(pi.hProcess,INFINITE); }
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return result==0;
}
}
int logoutWorker() {
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE); DWORD n=0; BYTE confirmed=0;
    if(GetFileType(input)!=FILE_TYPE_PIPE || !ReadFile(input,&confirmed,1,&n,nullptr) || n!=1 || confirmed!=1) return 1;
    return account::signOut().revocationConfirmed ? 0 : 1;
}
bool remove(HWND owner,bool ru) {
    wchar_t file[32768]{},system[MAX_PATH]{};
    if(!GetModuleFileNameW(nullptr,file,32768) || !GetSystemDirectoryW(system,MAX_PATH)) return false;
    std::wstring exe=file;
    bool needLogout=true;
    try { needLogout=account::signedIn(); } catch (...) { /* Absence is not confirmed. */ }
    bool revoked=!needLogout || logout(exe);
    try { vault::clear(); proxysettings::save({}); } catch(...) { return false; }
    // Use a fresh process for the final unlink: Windows locks a running image.
    // Pass paths as UTF-16 data, never interpolate filenames into shell syntax.
    auto path=encoded(exe); if(path.empty()) return false;
    std::wstring script=L"$ErrorActionPreference='Stop';$p=[Text.Encoding]::Unicode.GetString([Convert]::FromBase64String('"+path+L"'));";
    script+=L"$parent=Get-Process -Id "+std::to_wstring(GetCurrentProcessId())+L" -ErrorAction SilentlyContinue;if($parent){$parent.WaitForExit()};";
    script+=LR"PS(
$errors=@()
try {
  $key=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Microsoft\Windows\CurrentVersion\Run',$true)
  if($key){try {
    $registered=$key.GetValue('CodexQuotaBar')
    if($registered -in @(('"'+$p+'"'),('"'+$p+'" --privacy'))){$key.DeleteValue('CodexQuotaBar',$false)}
  } finally {$key.Dispose()}}
} catch {$errors+='CodexQuotaBar (Run)'}
try {
  $shell=New-Object -ComObject WScript.Shell
  $dirs=@([IO.Path]::GetDirectoryName($p),[Environment]::GetFolderPath('DesktopDirectory'),[Environment]::GetFolderPath('Startup'))
  foreach($dir in ($dirs|Select-Object -Unique)){
    if(!$dir -or ![IO.Directory]::Exists($dir)){continue}
    foreach($link in [IO.Directory]::EnumerateFiles($dir,'*.lnk')){
      if($shell.CreateShortcut($link).TargetPath -eq $p){[IO.File]::Delete($link)}
    }
  }
} catch {$errors+='*.lnk'}
foreach($f in ($p+'.ini'),($p+'.alerts.log'),$p){try {[IO.File]::Delete($f)} catch {$errors+=$f}}
)PS";
    script+=ru?L"$msg='Не удалось удалить:';":L"$msg='Could not remove:';";
    script+=L"if($errors.Count){Add-Type -AssemblyName System.Windows.Forms;[void][Windows.Forms.MessageBox]::Show(($msg+[Environment]::NewLine+($errors -join [Environment]::NewLine)),'QuotaBar')}";
    PROCESS_INFORMATION pi{};
    auto shell=std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    if(!launch(shell,L"-NoLogo -NoProfile -NonInteractive -EncodedCommand "+encoded(script),pi)) return false;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    if(!revoked) MessageBoxW(owner,ru?L"Локальный токен удалён. Сервер не подтвердил отзыв доступа.":L"Local token removed. The server did not confirm revocation.",L"QuotaBar",MB_OK|MB_ICONWARNING);
    return true;
}
}
