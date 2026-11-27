@echo off
setlocal
cd /d "%~dp0"

echo ========================================================
echo Iniciando automatizacao de compilacao do MuMain (x86 Release)
echo ========================================================

echo [1/6] Encerrando processos residuais do dotnet...
taskkill /f /im dotnet.exe >nul 2>&1

echo [2/6] Atualizando submodulos do Git (recursivo)...
git submodule update --init --recursive

echo [3/6] Removendo cache e pastas antigas (out e .nuget vazia)...
if exist out (
    attrib -r -h -s out /s /d >nul 2>&1
    rmdir /s /q out >nul 2>&1
)
if exist out powershell -Command "Remove-Item -Recurse -Force 'out' -ErrorAction SilentlyContinue"

:: Remove a pasta .nuget local para forcar o uso do cache global padrao
if exist .nuget (
    attrib -r -h -s .nuget /s /d >nul 2>&1
    rmdir /s /q .nuget >nul 2>&1
)

echo [4/6] Restaurando pacotes NuGet globalmente...
dotnet restore ClientLibrary\MUnique.Client.Library.csproj
if %errorlevel% neq 0 goto :error

echo [5/6] Criando arquivos DLL faltantes em src\bin...
if not exist src\bin mkdir src\bin
if not exist src\bin\ogg.dll type nul > src\bin\ogg.dll
if not exist src\bin\vorbisfile.dll type nul > src\bin\vorbisfile.dll

echo [6/6] Configurando e compilando o MuMain com CMake...
cmake --preset windows-x86
if %errorlevel% neq 0 goto :error

cmake --build --preset windows-x86-release
if %errorlevel% neq 0 goto :error

echo ========================================================
echo [SUCESSO!] O Main.exe foi gerado com sucesso em:
echo out\build\windows-x86\src\Release\Main.exe
echo ========================================================
goto :end

:error
echo ========================================================
echo [ERRO] Ocorreu uma falha durante o processo. Verifique os logs acima.
echo ========================================================

:end
pause
