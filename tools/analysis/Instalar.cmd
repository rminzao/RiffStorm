@echo off
setlocal
cd /d "%~dp0"
echo Instalacao local do analisador de guitarra. Requer uv, internet e alguns GB livres.
uv venv --python 3.12 --allow-existing .venv || goto erro
uv pip install --python .venv\Scripts\python.exe torch==2.8.0 torchaudio==2.8.0 --torch-backend=auto || goto erro
uv pip install --python .venv\Scripts\python.exe -r requirements.txt || goto erro
.venv\Scripts\python.exe -B -c "from separate import model; model()" || goto erro
echo Analise de guitarra pronta. Abra o editor e importe a musica.
pause
exit /b 0
:erro
echo Nao foi possivel instalar. Confira se o uv esta instalado e se ha conexao.
pause
exit /b 1
