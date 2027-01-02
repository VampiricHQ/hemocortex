CREATE FUNCTION nightly() RETURNS TEXT
    LANGUAGE sql AS $body$ SELECT 'After dark'; $body$;
CREATE TABLE stories (slug TEXT PRIMARY KEY, title TEXT DEFAULT nightly());
CREATE VIEW daily AS SELECT title FROM stories;
CREATE EXTENSION vector;
