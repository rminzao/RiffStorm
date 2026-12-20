"""RiffStorm | MP3 e MP4. Python 3.9+, FFmpeg, FFprobe e yt-dlp no PATH."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from typing import NamedTuple
from urllib.parse import parse_qs, urlsplit


class Faixa(NamedTuple):
    artista: str
    titulo: str
    video: str
    segundos: int
    loja: str

    @property
    def url(self):
        return "https://www.youtube.com/watch?v=" + self.video

    @property
    def nome(self):
        return self.artista.replace("/", "-") + " - " + self.titulo


FAIXAS = [
    Faixa("Foghat", "Slow Ride", "HFgrkLzbZOs", 494, "fool-for-the-city-foghat/0603497875986"),
    Faixa("Pat Benatar", "Hit Me With Your Best Shot", "rXs9MXrHxVE", 171, "crimes-of-passion-pat-benatar/0094632127556"),
    Faixa("AC/DC", "Thunderstruck", "lhg9bYNLvOg", 292, "the-razors-edge-ac-dc/0886444890151"),
    Faixa("Alice Cooper", "School's Out", "37ALmuMSHEI", 210, "schools-out-alice-cooper/0081227858766"),
    Faixa("Black Sabbath", "Paranoid", "I-ZQZC4lUfk", 167, "the-ultimate-collection-black-sabbath/0603497870530"),
    Faixa("Cream", "Sunshine of Your Love", "f3y8jf01UY8", 250, "disraeli-gears-cream/e6svxs5249dhc"),
]

BASE = Path(__file__).resolve().parent
FORMATOS = {"mp3": "Audios", "mp4": "Videos"}


class AcessoPendente(Exception):
    """O servidor exige interação do usuário."""


def video_id(texto):
    """Aceita um vídeo individual e descarta playlist, rastreamento e demais parâmetros."""
    url = texto.strip().strip('<>"')
    if "://" not in url:
        url = "https://" + url
    p = urlsplit(url)
    erro = ValueError("Cole um link de vídeo do YouTube, do YouTube Music ou de Shorts.")
    if p.scheme not in ("https", "http") or p.username or p.password:
        raise erro
    partes = p.path.strip("/").split("/")
    if p.hostname in ("youtu.be", "www.youtu.be") and len(partes) == 1:
        codigo = partes[0]
    elif p.hostname in ("youtube.com", "www.youtube.com", "m.youtube.com", "music.youtube.com"):
        if partes == ["watch"]:
            codigo = parse_qs(p.query).get("v", [""])[0]
        elif len(partes) == 2 and partes[0] in ("shorts", "embed", "live"):
            codigo = partes[1]
        else:
            raise erro
    else:
        raise erro
    if not re.fullmatch(r"[A-Za-z0-9_-]{11}", codigo):
        raise erro
    return codigo


def nome_seguro(titulo, codigo):
    titulo = re.sub(r'[\x00-\x1f<>:"/\\|?*]', " ", titulo)
    titulo = " ".join(titulo.split())[:100].strip(" .") or "Video"
    return f"{titulo} [{codigo}]"


def executar(programa, argumentos, cwd, limite=3600):
    exe = shutil.which(programa)
    if not exe:
        raise RuntimeError(f"Não encontrei {programa} no PATH. Confira o LEIA-ME.txt.")
    p = subprocess.run([exe, *argumentos], cwd=cwd, stdin=subprocess.DEVNULL,
                       capture_output=True, text=True, encoding="utf-8", errors="replace",
                       timeout=limite, check=False)
    if p.returncode:
        erro = p.stderr.strip() or p.stdout.strip() or f"Erro em {programa}"
        if programa == "yt-dlp":
            if any(x in erro.lower() for x in ("sign in", "not a bot", "confirm you're",
                                               "login required", "captcha")):
                raise AcessoPendente("O YouTube pediu login ou verificação. Download interrompido.")
            if any(x in erro.lower() for x in ("failed to resolve", "getaddrinfo failed",
                                               "name resolution")):
                raise AcessoPendente("Não consegui conectar ao YouTube. Confira a rede e tente de novo.")
        raise RuntimeError(erro.splitlines()[-1][:300])
    return p.stdout


def baixar(codigo, formato, pasta):
    opcoes = ["-f", "bestaudio/best"] if formato == "mp3" else [
        "-f", "bv[height<=1080]+ba/b[height<=1080]/bv+ba/b",
        "-S", "res:1080,vcodec:h264,acodec:aac", "--merge-output-format", "mkv"]
    print("  Buscando no YouTube...", flush=True)
    saida = executar("yt-dlp", [
        "--ignore-config", "--no-plugin-dirs", "--no-playlist", "--no-progress",
        "--no-overwrites", "--no-simulate", "--encoding", "utf-8",
        "--match-filters", "!is_live", "--socket-timeout", "20", "--retries", "1",
        "--extractor-retries", "1", "--print", "after_move:%(title)j", *opcoes,
        "-o", "fonte.%(ext)s", "--", "https://www.youtube.com/watch?v=" + codigo
    ], pasta)
    arquivos = [p for p in pasta.glob("fonte.*") if p.is_file() and p.suffix != ".part"]
    if len(arquivos) != 1 or not saida.strip():
        raise RuntimeError("Não recebi um arquivo completo. Transmissão ao vivo não é suportada.")
    return arquivos[0], json.loads(saida.strip().splitlines()[-1])


def sondar(arquivo, pasta):
    dados = json.loads(executar("ffprobe", [
        "-v", "error", "-protocol_whitelist", "file,pipe", "-of", "json", "-show_entries",
        "stream=codec_type,codec_name,pix_fmt,channels:stream_disposition=attached_pic:format=duration",
        str(arquivo)
    ], pasta))
    streams = dados.get("streams", [])
    audio = next((s for s in streams if s["codec_type"] == "audio"), None)
    video = next((s for s in streams if s["codec_type"] == "video" and
                  not s.get("disposition", {}).get("attached_pic")), None)
    if not audio:
        raise RuntimeError("A fonte não tem som.")
    return audio, video, float(dados.get("format", {}).get("duration") or 0)


def converter(origem, formato, pasta, faixa):
    audio, video, duracao = sondar(origem, pasta)
    arquivo = pasta / ("pronto." + formato)
    args = ["-v", "error", "-nostdin", "-n", "-xerror", "-protocol_whitelist", "file,pipe",
            "-i", str(origem), "-map_metadata", "-1", "-map_chapters", "-1"]
    if formato == "mp3":
        args += ["-map", "0:a:0", "-vn", "-id3v2_version", "3"]
        if audio["codec_name"] == "mp3":
            args += ["-c:a", "copy"]
        else:
            args += ["-c:a", "libmp3lame", "-b:a", "320k", "-ar", "44100", "-ac", "2"]
    else:
        if not video:
            raise RuntimeError("Escolha um vídeo com som para gerar MP4. Para áudio, use MP3.")
        args += ["-map", "0:V:0", "-map", "0:a:0", "-movflags", "+faststart"]
        if video["codec_name"] == "h264" and video.get("pix_fmt") == "yuv420p":
            args += ["-c:v", "copy"]
        else:
            args += ["-c:v", "libx264", "-preset", "veryfast", "-crf", "19", "-pix_fmt",
                     "yuv420p", "-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2"]
        if audio["codec_name"] == "aac" and audio.get("channels", 3) <= 2:
            args += ["-c:a", "copy"]
        else:
            args += ["-c:a", "aac", "-b:a", "192k", "-ac", "2"]
    if faixa:
        args += ["-metadata", "artist="+faixa.artista, "-metadata", "title="+faixa.titulo]
    print(f"  Preparando {formato.upper()}...", flush=True)
    executar("ffmpeg", [*args, str(arquivo)], pasta)
    som, imagem, tempo = sondar(arquivo, pasta)
    if formato == "mp4" and (not imagem or imagem["codec_name"] != "h264" or som["codec_name"] != "aac"):
        raise RuntimeError("O MP4 não tem vídeo H.264 e som AAC.")
    if formato == "mp3" and som["codec_name"] != "mp3":
        raise RuntimeError("Formato de áudio inesperado.")
    if tempo <= 0 or (duracao and abs(duracao - tempo) > 2):
        raise RuntimeError("Duração do arquivo inconsistente.")
    return arquivo, tempo


def preparar(codigo, formato, destino, local=None):
    destino.mkdir(parents=True, exist_ok=True)
    faixa = next((f for f in FAIXAS if f.video == codigo), None)
    nome = faixa.nome if faixa else (local.stem if local else None)
    print(f"\n{nome or codigo}", flush=True)
    if nome:
        existente = destino / (nome + "." + formato)
    else:
        existente = next((p for p in destino.glob("*." + formato)
                          if p.stem.endswith(" [" + codigo + "]")), None)
    if existente and existente.exists():
        print("  Já existe. Mantive o arquivo original.", existente)
        return
    with tempfile.TemporaryDirectory(dir=destino) as temp:
        pasta = Path(temp).resolve()
        if local:
            origem = local.resolve(strict=True)
            if not origem.is_file():
                raise ValueError("Informe o caminho de um arquivo local.")
        else:
            origem, titulo = baixar(codigo, formato, pasta)
            nome = nome or nome_seguro(titulo, codigo)
        arquivo, tempo = converter(origem, formato, pasta, faixa)
        if faixa and not local and abs(tempo-faixa.segundos) > 15:
            print("  Atenção, a duração difere da referência. Confira a versão antes de mapear.")
        final = destino / (nome + "." + formato)
        if final.exists():
            raise FileExistsError(str(final))
        arquivo.rename(final)
        print(f"  Salvo ({tempo:.1f} s) em {final}")


def menu(links=False):
    print("RIFFSTORM    /    YOUTUBE    /    MP3 + MP4\n")
    for n, f in enumerate(FAIXAS, 1):
        print(f"  {n}   {f.artista} - {f.titulo}")
        if links:
            print("      "+f.url+"\n      https://www.qobuz.com/us-en/album/"+f.loja)


def main():
    ap = argparse.ArgumentParser(description="YouTube e arquivos locais em MP3 ou MP4 com som.")
    op = ap.add_mutually_exclusive_group()
    op.add_argument("--listar", action="store_true", help="Mostra os links sem baixar.")
    op.add_argument("--todas", action="store_true", help="Tenta as seis faixas.")
    op.add_argument("--faixa", type=int, choices=range(1, len(FAIXAS)+1), help="Escolha de 1 a 6.")
    op.add_argument("--url", help="Link de um vídeo do YouTube.")
    ap.add_argument("--arquivo", type=Path, help="Converte um arquivo local. Pode usar com --faixa.")
    ap.add_argument("--formato", choices=FORMATOS, type=str.lower, help="Padrão da linha de comando: mp3.")
    ap.add_argument("--destino", type=Path, help="Pasta de saída. Padrão: Audios ou Videos.")
    a = ap.parse_args()
    if a.arquivo and (a.todas or a.url or a.listar):
        ap.error("--arquivo é para um arquivo local, opcionalmente com --faixa")
    if a.listar:
        menu(True)
        return 0
    if not (a.faixa or a.todas or a.url is not None or a.arquivo):
        menu()
        print("\n  T   As seis faixas")
        print("  A   Converter um arquivo deste PC")
        escolha = input("\nCole um link, digite uma opção ou tecle Enter para sair\n> ").strip()
        if not escolha:
            return 0
        if escolha.lower() == "t":
            a.todas = True
        elif escolha.lower() == "a":
            caminho = input("Arraste o arquivo para cá e aperte Enter\n> ").strip().strip('"')
            if not caminho:
                return 0
            a.arquivo = Path(caminho)
        elif escolha in [str(i+1) for i in range(len(FAIXAS))]:
            a.faixa = int(escolha)
        else:
            a.url = escolha
        if not a.formato:
            opcao = input("\n  1   MP3 para ouvir ou jogar\n  2   MP4 com som\nFormato [1] > ").strip().lower()
            a.formato = {"": "mp3", "1": "mp3", "mp3": "mp3", "2": "mp4", "mp4": "mp4"}.get(opcao)
            if not a.formato:
                ap.error("Escolha 1 para MP3 ou 2 para MP4.")
    formato = a.formato or "mp3"
    destino = (a.destino or BASE / FORMATOS[formato]).resolve()
    if a.todas:
        codigos = [f.video for f in FAIXAS]
    elif a.faixa:
        codigos = [FAIXAS[a.faixa-1].video]
    elif a.arquivo:
        codigos = [None]
    else:
        try:
            codigos = [video_id(a.url)]
        except ValueError as exc:
            ap.error(str(exc))
    if not a.arquivo:
        print("\nUse apenas conteúdo que você tem autorização para baixar.")
    print("Pasta:", destino)
    falhou = False
    for codigo in codigos:
        try:
            preparar(codigo, formato, destino, a.arquivo)
        except AcessoPendente as exc:
            print(exc)
            print("Se você já tem o arquivo, abra o menu e escolha A para converter.")
            return 3
        except (OSError, RuntimeError, subprocess.TimeoutExpired, ValueError, KeyError, IndexError) as exc:
            print("  Falha:", exc)
            falhou = True
    return int(falhou)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (KeyboardInterrupt, EOFError):
        sys.exit(130)
