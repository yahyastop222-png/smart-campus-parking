# Third-party code

Everything in this folder was written by other people and is included unchanged, so the project
builds without downloading anything. None of it contains project rules; the project's own code is
in `src/` and `tests/`.

| Folder | What it is | Version | Licence | Used for |
|---|---|---|---|---|
| `sqlite/` | SQLite "amalgamation" (`sqlite3.c`, `sqlite3.h`) | 3.47.2 | Public domain | The database file `data/parking.db` |
| `httplib/` | cpp-httplib (`httplib.h`, one header) | 0.18.7 | MIT | The small web server behind the pages |
| `qrcodegen/` | QR Code generator by Project Nayuki | 1.8.0 | MIT | Drawing the QR codes on permits and visitor passes |
| `googletest/` | GoogleTest | 1.15.2 | BSD 3-Clause | The automated tests in `tests/` |

The fonts in `web/static/fonts/` are Barlow and Barlow Condensed (SIL Open Font Licence 1.1, see
`OFL-LICENSE.txt` in that folder).

Only one file in the project touches each library: `src/repositories/sqlite/Database.cpp` (SQLite),
`src/http/HttpServer.cpp` (cpp-httplib) and `src/views/Components.cpp` (QR codes). Replacing a library
means changing that one file.
