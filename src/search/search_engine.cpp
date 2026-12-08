#include "search_engine.hpp"
#include "snippet.hpp"

#include <algorithm>
#include <unordered_set>
#include <limits>
#include <stdexcept>
#include <utility>
#include <unordered_map>
#include <set>

namespace local_search {
namespace {

// Occurrences refer to the original UTF-8 document. Return only the actual
// matched surface forms, normalized in the same way as indexed tokens.
std::vector<std::string> CollectMatchedWords(
    std::string_view text, const std::vector<Occurrence>& matches) {
  std::unordered_set<std::string_view> seen;
  std::vector<std::string> words;

  for (const auto& match : matches) {
    if (match.begin_byte >= match.end_byte || match.end_byte > text.size()) {
      throw std::logic_error("Invalid matched occurrence");
    }
    const auto original = text.substr(
        match.begin_byte, match.end_byte - match.begin_byte);
    if (!seen.insert(original).second) {
      continue;
    }
    std::string normalized;
    TextProcessor::Normalize(original).toUTF8String(normalized);
    words.push_back(std::move(normalized));
  }

  std::sort(words.begin(), words.end());
  words.erase(std::unique(words.begin(), words.end()), words.end());
  return words;
}

}  // namespace

SearchEngine::SearchEngine(DocumentStore &store)
    : store_(store), next_document_id_(1) {}

void SearchEngine::Restore() {
  InvertedIndex new_index;
  DocumentId max_id = 0;
  for (const Document &document : store_.LoadAll()) {
    std::vector<Token> normalized_text =
        TextProcessor::Process(document.text);
    new_index.AddDocument(document.id, normalized_text);
    max_id = std::max(max_id, document.id);
  }
  if (max_id == std::numeric_limits<DocumentId>::max()) {
    throw std::overflow_error("Cannot issue the next document ID");
  }
  index_.Swap(new_index);
  next_document_id_ = max_id + 1;
}

AddedDocument SearchEngine::AddDocument(std::string title, std::string text) {
  std::vector<Token> normalized_text = TextProcessor::Process(text);
  AddedDocument result;
  result.document_id = next_document_id_;
  result.title = title;
  result.word_count = normalized_text.size();

  Document document(next_document_id_, title, text);

  store_.Save(document);

  try {
    index_.AddDocument(next_document_id_, normalized_text);
  } catch (...) {
    store_.Remove(next_document_id_);
    throw;
  }

  ++next_document_id_;
  return result;
}

Document SearchEngine::GetDocument(DocumentId document_id) const {
    return store_.Get(document_id);
}

DocumentWithMatches SearchEngine::GetDocumentWithMatches(
    DocumentId document_id, std::string query) const {
  Document document = store_.Get(document_id);
  if (query.empty()) {
    return {std::move(document), {}};
  }

  std::unordered_set<std::string> lemmas;
  for (const auto& token : TextProcessor::Process(query)) {
    if (token.lemmas.empty()) {
      lemmas.insert(token.word);
    } else {
      lemmas.insert(token.lemmas.begin(), token.lemmas.end());
    }
  }

  std::vector<Occurrence> matches;
  for (const auto& lemma : lemmas) {
    const auto* postings = index_.Find(lemma);
    if (postings == nullptr) {
      continue;
    }
    const auto posting = std::find_if(
        postings->begin(), postings->end(), [document_id](const auto& item) {
          return item.document_id == document_id;
        });
    if (posting != postings->end()) {
      matches.insert(matches.end(), posting->occurrences.begin(),
                     posting->occurrences.end());
    }
  }

  auto words = CollectMatchedWords(document.text, matches);
  return {std::move(document), std::move(words)};
}

std::vector<SearchResult> SearchEngine::Search(std::string query,
                                               std::size_t limit) const {

  if (limit == 0 || limit > 100) {
    throw std::invalid_argument("Limit must be between 1 and 100");
  }

  auto normalized_query = TextProcessor::Process(query);

  if (normalized_query.empty()) {
    throw std::invalid_argument("Query contains no words");
  }
  std::unordered_map<DocumentId, double> candidates;
  std::unordered_set<const std::vector<Posting>*> matching_postings;
  const std::size_t document_count = index_.DocumentCount();
  const double average_document_length = index_.AverageDocumentLength();

  std::set<std::vector<std::string>> query_groups;

  for (const auto& token : normalized_query) {
      auto lemmas = token.lemmas;

      if (lemmas.empty()) {
          lemmas.push_back(token.word);
      }

      // Одинаковые группы должны совпадать независимо от порядка лемм.
      std::sort(lemmas.begin(), lemmas.end());
      lemmas.erase(
          std::unique(lemmas.begin(), lemmas.end()),
          lemmas.end());

      query_groups.insert(std::move(lemmas));
  }

  for (const auto& group : query_groups) {
      // Лучший вклад этой группы для каждого документа.
      std::unordered_map<DocumentId, double> best_scores;

      for (const auto& lemma : group) {
          const auto* postings = index_.Find(lemma);
          if (postings == nullptr) {
              continue;
          }

          matching_postings.insert(postings);
          const std::size_t document_frequency = postings->size();

          for (const auto& posting : *postings) {
              const double score = Bm25Contribution(
                  posting.occurrences.size(),
                  document_frequency,
                  document_count,
                  index_.GetDocumentLength(posting.document_id),
                  average_document_length);

              auto& best = best_scores[posting.document_id];
              best = std::max(best, score);
          }
      }

      // Между разными группами вклады складываются.
      for (const auto& [document_id, score] : best_scores) {
          candidates[document_id] += score;
      }
  }
  // Пока сохраняем только ID и рейтинг.
  std::vector<SearchResult> result;
  result.reserve(candidates.size());

  for (const auto& [document_id, score] : candidates) {
    SearchResult item;
    item.document_id = document_id;
    item.score = score;
    result.push_back(std::move(item));
  }

  std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
    if (a.score != b.score) {
      return a.score > b.score;
    }
    return a.document_id < b.document_id;
  });

  if (result.size() > limit) {
    result.resize(limit);
  }

  // Загружаем документы только для итоговой выдачи.
  for (auto& item : result) {
    Document document = store_.Get(item.document_id);
    item.title = std::move(document.title);

    std::vector<Occurrence> matches;
    for (const auto* postings : matching_postings) {
      // Restore reads documents in ID order, and uploads append increasing IDs.
      const auto posting = std::lower_bound(
          postings->begin(), postings->end(), item.document_id,
          [](const Posting& entry, DocumentId id) { return entry.document_id < id; });
      if (posting != postings->end() && posting->document_id == item.document_id) {
        matches.insert(matches.end(), posting->occurrences.begin(), posting->occurrences.end());
      }
    }
    item.matched_words = CollectMatchedWords(document.text, matches);
    item.snippet = MakeSnippet(document.text, std::move(matches));
  }

  return result;
}
} // namespace local_search
