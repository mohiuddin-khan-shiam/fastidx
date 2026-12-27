# BM25 Relevance Ranking

Okapi BM25 scores documents by balancing term frequency saturation (`k1 = 1.2`)
and document length normalization (`b = 0.75`). Inverse document frequency (IDF)
ensures rare, specific terms contribute far more weight than common terms.

Compared to naive substring grep, BM25 ranking surfaces the most relevant
document first—even across large heterogeneous documentation repositories.
