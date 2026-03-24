@echo off
echo.
echo ===========================================================================
echo                Sistema de Gerenciamento de Imagens PGM
echo                         Arvore-B de Ordem 3
echo ===========================================================================
echo.
echo Compilando o programa...
gcc -o sistema *.c -Wall 2>nul

if %errorlevel% neq 0 (
    echo.
    echo [ERRO] Falha na compilacao!
    echo Verifique se o GCC esta instalado corretamente.
    pause
    exit /b 1
)

echo Compilacao concluida com sucesso!
echo.
echo Executando o sistema...
echo ===========================================================================
echo.

sistema.exe

echo.
echo ===========================================================================
echo                              Sistema encerrado
echo ===========================================================================
pause
