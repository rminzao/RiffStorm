"""Generate a deterministic Obsidian index. Validate links without Obsidian."""
import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2] / "studio/obsidian/RiffStorm"
INDEX = ROOT / "Painel.md"


def read(path):
    return path.read_text(encoding="utf-8")


def generate():
    roadmap = read(ROOT / "Roadmap.md")
    decisions = read(ROOT / "Decisoes/Registro.md")
    titles = re.findall(r"^## (D\d{3} · .+)$", decisions, re.M)
    tasks = re.findall(r"^- \[([ x])\] ([A-Z]\d{2}) · ([^.]+)\. (.+)$", roadmap, re.M)
    if not titles or len(titles) != decisions.count("\n## "):
        raise ValueError("Decisão sem número ou título")
    if len({t[:4] for t in titles}) != len(titles):
        raise ValueError("Identificador de decisão repetido")
    if not tasks or len(tasks) != roadmap.count("- [") or len({task[1] for task in tasks}) != len(tasks):
        raise ValueError("Tarefa sem responsável ou com número repetido")
    done = sum(mark == "x" for mark, *_ in tasks)
    lines = ["# Painel de produção", "", "[[Projeto]] · [[Roadmap]] · [[Equipe/Contratos]]",
             "", "Gerado por tools/studio/vault.py a partir do roteiro e do registro de decisões.",
             "", f"**{done} de {len(tasks)} tarefas concluídas** · {len(titles)} decisões registradas",
             "", "## Decisões recentes", ""]
    lines.extend(f"- [[Decisoes/Registro#{title}|{title}]]" for title in reversed(titles))
    lines.extend(["", "## Próximas entregas", ""])
    for mark, number, owner, goal in tasks:
        if mark == " ":
            lines.append(f"- **{number} · {owner}** — {goal}")
    return "\n".join(lines) + "\n"


def check_links():
    nodes = {}
    for path in ROOT.rglob("*"):
        if not path.is_file() or any(s.startswith(".") for s in path.relative_to(ROOT).parts):
            continue
        if path.is_symlink() or not path.resolve().is_relative_to(ROOT.resolve()):
            raise ValueError(f"Caminho fora do cofre em {path}")
        rel = path.relative_to(ROOT)
        key = (rel.with_suffix("") if path.suffix == ".md" else rel).as_posix()
        nodes[key] = read(path) if path.suffix == ".md" else ""
    edges = {}
    for source, content in nodes.items():
        edges[source] = set()
        for raw in re.findall(r"\[\[([^\]\n]+)\]\]", content):
            name, _, section = raw.split("|", 1)[0].partition("#")
            if name not in nodes:
                raise ValueError(f"Link quebrado em {source} → {name}")
            if section and section not in re.findall(r"^#+ (.+)$", nodes[name], re.M):
                raise ValueError(f"Seção ausente em {source} → {raw}")
            edges[source].add(name)
    todo = ["Projeto"]
    seen = set()
    while todo:
        note = todo.pop()
        if note not in seen:
            seen.add(note)
            todo.extend(edges[note] - seen)
    isolated = sorted(set(nodes) - seen)
    if isolated:
        raise ValueError("Notas ou imagens sem ligação com Projeto.md — " + ", ".join(isolated))
    print(f"Cofre RiffStorm OK — {len(nodes)} arquivos e {sum(map(len, edges.values()))} links")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--write", action="store_true", help="Atualizar apenas o painel gerado")
    args = parser.parse_args()
    content = generate()
    if args.write:
        if INDEX.is_symlink() or not INDEX.resolve().is_relative_to(ROOT.resolve()):
            raise ValueError("Destino de painel inválido")
        if not INDEX.exists() or read(INDEX) != content:
            INDEX.write_text(content, encoding="utf-8", newline="\n")
    if not INDEX.exists() or read(INDEX) != content:
        raise ValueError("Atualize o painel com python -B tools/studio/vault.py --write")
    check_links()


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as problem:
        sys.exit(str(problem))
