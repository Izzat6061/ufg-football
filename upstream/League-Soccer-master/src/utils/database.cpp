// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#include "database.hpp"

#include "base/log.hpp"
#include "sqlite3.h"

namespace blunted {

Database::Database() : db(0) {}

Database::~Database() {
  if (db)
    sqlite3_close(db);
}

bool Database::Load(const std::string& filename) {
  // close previously opened db
  if (db)
    sqlite3_close(db);

  int value = sqlite3_open_v2(filename.c_str(), &db, SQLITE_OPEN_READWRITE, 0);
  if (value) {
    // Log(e_FatalError, "Database", "Database", "Could not open database '" + filename + "'");
    return false;
  } else
    return true;
}

bool Database::Execute(const std::string& query) {
  char* error=nullptr;
  const int result=sqlite3_exec(db,query.c_str(),nullptr,nullptr,&error);
  if(error){Log(e_Error,"Database","Execute",error);sqlite3_free(error);}
  return result==SQLITE_OK;
}

std::unique_ptr<DatabaseResult> Database::Query(const std::string& query) {
  int rows, columns;
  char** result;
  char* errorMsg = nullptr;

  int returnValue = sqlite3_get_table(db, query.c_str(), &result, &rows, &columns, &errorMsg);
  if (errorMsg) {
    std::string errorMsgStr = errorMsg;
    Log(e_FatalError, "Database", "Query",
        "SQLite error message: '" + errorMsgStr + "' for query: '" + query + "'");
    sqlite3_free(errorMsg);
  }

  auto dbresult = std::make_unique<DatabaseResult>();

  // header
  for (int i = 0; i < columns; i++) {
    // printf("1st row heading: %s\n", result[i]);
    dbresult->header.push_back(result[i]);
  }

  // data
  for (int r = 0; r < rows; r++) {
    std::vector<std::string> tmpRow;
    for (int c = 0; c < columns; c++) {
      if (result[(r + 1) * columns + c] == nullptr) {
        tmpRow.push_back("");
      } else {
        // printf("data: %s\n", result[(r + 1) * columns + c]);
        tmpRow.push_back(result[(r + 1) * columns + c]);
      }
    }
    dbresult->data.push_back(tmpRow);
  }

  sqlite3_free_table(result);

  return dbresult;
}

}  // namespace blunted
