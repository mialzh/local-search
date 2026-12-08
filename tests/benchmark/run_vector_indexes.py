import argparse
import hashlib
import math
import re
import subprocess
from pathlib import Path


HERE = Path(__file__).resolve().parent


def split_text(text):
    """Mirror the engine's 600–800 code point split and retain byte offsets."""
    begin = 0
    byte_begin = 0
    while begin < len(text):
        end = min(begin + 800, len(text))
        if end < len(text):
            paragraph = sentence = word = begin
            for i in range(begin + 599, end):
                if text[i] not in " \t\n":
                    continue
                word = i + 1
                if text[i] == "\n" and (text[i - 1] == "\n" or text[i - 3:i + 1] == "\r\n\r\n"):
                    paragraph = i + 1
                if text[i - 1] in ".!?":
                    sentence = i + 1
            end = next((pos for pos in (paragraph, sentence, word) if pos > begin), end)
        passage = text[begin:end]
        byte_end = byte_begin + len(passage.encode("utf-8"))
        yield byte_begin, byte_end, passage
        begin, byte_begin = end, byte_end


def synthetic_embedding(text):
    vector = [0.0] * 384
    for token in re.findall(r"\w+", text.casefold()):
        value = int.from_bytes(hashlib.blake2s(token.encode(), digest_size=4).digest(), "little")
        vector[(value >> 1) % len(vector)] += 1 if value & 1 else -1
    norm = math.sqrt(sum(x * x for x in vector)) or 1.0
    return [x / norm for x in vector]


def service_embeddings(address, passages, queries):
    import grpc
    import embedding_pb2 as pb
    import embedding_pb2_grpc as pb_grpc

    with grpc.insecure_channel(address) as channel:
        stub = pb_grpc.EmbeddingServiceStub(channel)
        vectors = []
        for start in range(0, len(passages), 64):
            batch = passages[start:start + 64]
            response = stub.EmbedPassages(pb.EmbedPassagesRequest(passages=batch), timeout=120)
            if len(response.embeddings) != len(batch):
                raise ValueError("Unexpected number of passage embeddings")
            vectors.extend(embedding.values for embedding in response.embeddings)
        query_vectors = [
            stub.EmbedQuery(pb.EmbedQueryRequest(query=query), timeout=30).values for query in queries
        ]
    return vectors, query_vectors


def main():
    parser = argparse.ArgumentParser(description="Compare KD-tree and linear vector search")
    parser.add_argument("binary", type=Path)
    parser.add_argument("--documents", type=Path, default=HERE / "documents")
    parser.add_argument("--queries", type=Path, default=HERE / "queries.txt")
    parser.add_argument("--address", default="127.0.0.1:50051")
    parser.add_argument("--limit", type=int, default=5)
    parser.add_argument("--rounds", type=int, default=200)
    parser.add_argument("--synthetic", action="store_true", help="use hashed word vectors offline")
    args = parser.parse_args()
    if args.rounds <= 0 or args.limit <= 0:
        parser.error("--rounds and --limit must be positive")

    documents = [
        list(split_text(path.read_bytes().decode("utf-8-sig")))
        for path in sorted(args.documents.glob("*.txt"))
    ]
    documents = [document for document in documents if document]
    queries = [line.strip() for line in args.queries.read_text(encoding="utf-8").splitlines() if line.strip()]
    if not documents or not queries:
        parser.error("provide at least one nonempty document and query")

    passages = [text for document in documents for _, _, text in document]
    if args.synthetic:
        print("Embeddings: synthetic hashed word vectors", flush=True)
        vectors = list(map(synthetic_embedding, passages))
        query_vectors = list(map(synthetic_embedding, queries))
    else:
        print(f"Embeddings: gRPC service at {args.address}", flush=True)
        vectors, query_vectors = service_embeddings(args.address, passages, queries)

    def format_vector(vector):
        if len(vector) != 384 or any(not math.isfinite(value) for value in vector):
            raise ValueError("Expected 384 finite coordinates")
        return " ".join(map(str, vector))

    rows = [f"{len(documents)} {len(queries)} {args.limit} {args.rounds}"]
    passage_vectors = iter(vectors)
    for document in documents:
        rows.append(str(len(document)))
        for begin, end, _ in document:
            rows.append(f"{begin} {end} {format_vector(next(passage_vectors))}")
    rows.extend(map(format_vector, query_vectors))
    subprocess.run([str(args.binary.resolve())], input="\n".join(rows), text=True, check=True)


if __name__ == "__main__":
    main()
