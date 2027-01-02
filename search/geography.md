# Nearby venues

The experimental Blood 0.0.24 API in [geo.blood](geo.blood) and [geo_search.blood](geo_search.blood) finds published points within an inclusive radius. It returns a permitted total and nearest-first IDs with their source revision. The caller can fetch venue details separately under current permissions.

## Set up and query

Use the `hc_search` dependency described in the [package guide](README.md). The trusted host installs `hemocortex.ACCESS_SCHEMA` once, applies `hc_search.GEO_SCHEMA` once and administers project membership and read shares. The optional application table is `venues(project, owner, id, revision, longitude_e6, latitude_e6, srid, published)`. Its primary key is `(project,owner,id)`. Store each point on its source row so location, publication and revision commit together. Only SRID 4326 is accepted.

Issue an authenticated `hemocortex.AppSession` with a table grant on `venues` containing `owner`, `id`, `revision`, `longitude_e6`, `latitude_e6`, `srid` and `published`. Enable `shared_read` only for roles that should read shared venues. Keep the store, session and grant construction in the host. A grant with coordinate columns permits reading those columns. Expose this fixed query to clients when they should receive only IDs and distances.

```blood
namespace example

pub fn around_dateline(db: hemocortex.Store, session: hemocortex.AppSession)
    -> hc_search.GeoPage needs { std.sys.Fs } fails { sql.Error } {
    let center = hc_search.GeoPoint.wgs84(179.9, 0.0)?
    hc_search.nearby(db, session, hc_search.GeoQuery {
        center, radius_m: 25_000.0, limit: 10
    })?
}
```

Use `nearby_history` with a `hemocortex.HistoryDb` for an actively archived journal. Each call invokes `query_as` once on a fresh committed snapshot, including every offset page. The SQL shape is constant. It selects only published points after the engine has applied project, ownership, share, column and membership rules. A restored journal requires a new authenticated session. Changing a grant set also requires advancing the membership epoch.

### Coordinates, distance and bounds

- Supply longitude first, east positive in [−180°, 180°], and latitude second, north positive in [−90°, 90°]. `GeoPoint.wgs84` validates finite degrees before rounding each to the nearest millionth of a degree, half away from zero. Persist its integer fields. The coordinate grid is about 11 cm per latitude step.
- `distance_metres(a,b)` uses binary64 great-circle arithmetic and a sphere of radius 6,371,008.7714150598 m. The angle uses the two-argument arctangent of the cross-product length and dot product. The shortest longitude gap handles ±180°. All longitudes describe the same location at each pole.
- `within_metres(a,b,radius_m)` and search round distance and radius independently to the nearest micrometre, half away from zero, and include equality. Radius must be finite and between 0 and 20,016,000 m inclusive. The comparison scale is finer than the coordinate grid. The sphere approximates Earth and cannot provide micrometre positional accuracy.
- A page holds 1–50 results, default 20, with offset 0–1,024. The scanner requests at most 1,025 permitted published rows. The extra row detects overflow and fails the whole search if there are more than 1,024. The engine's authorization and input staging costs still apply. A malformed permitted projection, duplicate source key or invalid coordinate also fails the whole request.
- Results sort by integer `distance_um`, then owner and ID. `hit.metres()` converts to metres. Positions and totals may change between calls after edits or access changes.
- The default `.Box` mode filters the authorized snapshot in memory with a conservative latitude span and wrapped longitude gap. It admits every meridian if the cap touches a pole. Every survivor receives the same spherical distance check. Set `mode: .Scan` to bypass the box and evaluate every permitted point.

There is no stored spatial index, planner integration, SQL extension installation, ellipsoidal distance, altitude, coordinate conversion, geometry parser, polygon or spatial join. The point API and integer columns reject mixed reference systems. The host must reject other geometries before calling this API.

## Reference and recovery evidence

From the workspace root, run `blood check search/`, `blood lint search/` and `blood test --engine native search/`. The [point fixtures](geo_tests.blood) compare a 17-pair reference set, check full pages and test the candidate box against 1,859 exact-radius pairs. The [access tests](geo_access_tests.blood) cover private owners, another project, unpublished points, missing columns, revocation between pages, limits, rollback, a move, deletion and point-in-time recovery.

The local reference ran with networking disabled on a disposable PostgreSQL 17.11 instance using PostGIS 3.3.7 a0c7967. The cached image was `public.ecr.aws/supabase/postgres:17.11.0.006`, image ID `sha256:c141fd17ac6a76c4323e90b3aee8ff1a23d2e89e547c2b963cfadc309c079cc2`. All 17 distances were within 0.000001 m of `ST_Distance(a,b,false)` on the geography points. The two-argument default spheroid was outside this test. Sixteen radius decisions agreed with `ST_DWithin(a,b,r,false)`. At longitude 0° versus −79° on the North Pole, the reference returned distance zero and a false zero-radius predicate. Hemocortex includes the coincident points.

The table uses the ten published, shared point IDs in the [venue fixture](geo_tests.blood). The reference sorted by rounded micrometres and ID. Its second run used a GiST index with sequential scans disabled. The reference plan showed `Index Scan using venues_gix`. Hemocortex's bounding box and full scan agreed on all rows.

| Center (lon, lat) | Radius in metres | Hemocortex IDs | PostGIS scan | PostGIS GiST |
| --- | ---: | --- | --- | --- |
| 180, 0 | 11119.507974 | 3,4,1,2,8 | same | same |
| 180, 0 | 11119.507973 | 3,4,1,2,8 | 3,4 | 3,4 |
| 0, 89.9 | 22239.02 | 5,7,6 | same | same |
| 0, 90 | 11120 | 7,5,6 | same | same |
| 180, 0 | 0 | 3,4 | same | 3 |
| 0, −90 | 20015115 | 10,1,2,3,4,9,8,5,6,7 | same | same |

At the second boundary the reference distance exceeds the radius by under half a micrometre. Rounding includes the three tied IDs. In the zero-radius case both +180° and −180° are coincident under the Hemocortex rule. The recorded differences constrain the scope of the comparison.

### Reproduce the reference pages

Use an empty disposable database with this pinned PostGIS extension available. The following SQL contains only fictional points.

```sql
CREATE EXTENSION postgis;
SELECT current_setting('server_version'), PostGIS_Full_Version();
WITH fixtures(id,ax,ay,bx,by,r) AS (VALUES
 (1,0,0,0,0,0),(2,180,0,-180,0,0),(3,0,90,-79,90,0),
 (4,179.9,0,-179.9,0,22239),(5,0,0,1,0,111195.08),(6,0,0,-1,0,111195.081),
 (7,0,89.9,180,89.9,22240),(8,13,-89.999999,-174,-89.999999,0.223),
 (9,0,0,180,0,20015115),(10,0,0,179.999999,0,20015114.25),
 (11,0,0,0.000001,0,0.111), (12,-80.123456,40.654321,2.333333,49.888888,6400000),
 (13,15.12,0.001,-164.88,-0.000999,20015114.25),
 (14,70,80,160,80,1600000), (15,52,-90,33,90,20015115),
 (16,179.999999,45,-179.999999,45,0.158),(17,0,0,0,1,111195.08)),
points AS (SELECT id,r,ST_SetSRID(ST_MakePoint(ax,ay),4326)::geography a,
 ST_SetSRID(ST_MakePoint(bx,by),4326)::geography b FROM fixtures)
SELECT id,r,ST_Distance(a,b,false) meters, round(1000*ST_Distance(a,b,false)) mm,ST_DWithin(a,b,r,false) within_sphere FROM points ORDER BY id;

CREATE TABLE venues(id integer, pt geography(Point,4326));
INSERT INTO venues SELECT id,ST_SetSRID(ST_MakePoint(lon,lat),4326)::geography FROM (VALUES
  (1,179.9,0),(2,-179.9,0),(3,180,0),(4,-180,0),(5,0,89.9),(6,-180,89.9),
  (7,35,90),(8,180,0.1),(9,179.91,0.09),(10,0,-90)) AS v(id,lon,lat);
CREATE VIEW pages AS SELECT q.i, array_agg(id ORDER BY round(ST_Distance(v.pt,q.p,false)*1000000),id) AS ids
 FROM (SELECT i,ST_SetSRID(ST_MakePoint(lon,lat),4326)::geography AS p,r
       FROM (VALUES (1,180,0,11119.507974),(2,180,0,11119.507973),(3,0,89.9,22239.02),
                    (4,0,90,11120),(5,180,0,0),(6,0,-90,20015115)) AS x(i,lon,lat,r)) AS q
 JOIN venues v ON ST_DWithin(v.pt,q.p,q.r,false) GROUP BY q.i;
SELECT * FROM pages ORDER BY i;
CREATE INDEX venues_gix ON venues USING gist(pt);
SET enable_seqscan=off;
EXPLAIN (COSTS OFF) SELECT * FROM pages;
SELECT * FROM pages ORDER BY i;
```

