import argparse
import random
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description="Generate a larger corpus from the benchmark texts")
    parser.add_argument("output", type=Path)
    parser.add_argument("--count", type=int, default=500)
    parser.add_argument("--min-chars", type=int, default=10_000)
    args = parser.parse_args()
    if args.count <= 0 or args.min_chars <= 0:
        parser.error("--count and --min-chars must be positive")
    if args.output.exists() and any(args.output.iterdir()):
        parser.error("output directory must be empty")

    sources = Path(__file__).resolve().parent / "documents"
    texts = [path.read_text(encoding="utf-8").strip() for path in sorted(sources.glob("*.txt"))]
    randomizer = random.Random(42)
    args.output.mkdir(parents=True, exist_ok=True)
    for i in range(args.count):
        primary = i % len(texts)
        header = f"Подборка заметок {i + 1}"
        sections = [header, texts[primary]]
        length = len(header) + 2 + len(texts[primary])
        topics = [text for j, text in enumerate(texts) if j != primary]
        while length < args.min_chars:
            randomizer.shuffle(topics)
            for text in topics:
                sections.append(text)
                length += 2 + len(text)
                if length >= args.min_chars:
                    break
            topics = texts.copy()
        path = args.output / f"document-{i + 1:05d}.txt"
        with path.open("x", encoding="utf-8", newline="\n") as file:
            file.write("\n\n".join(sections) + "\n")


if __name__ == "__main__":
    main()
