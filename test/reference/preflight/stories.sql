CREATE TABLE stories (
    slug TEXT PRIMARY KEY,
    title TEXT NOT NULL,
    score BIGINT NOT NULL
);
CREATE INDEX ranked ON stories(score, slug);
SELECT slug, title FROM stories WHERE score > $1 ORDER BY score DESC, slug LIMIT $2;
