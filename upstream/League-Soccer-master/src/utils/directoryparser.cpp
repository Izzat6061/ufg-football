#include "directoryparser.hpp"

#include "base/log.hpp"
#include "base/utils.hpp"
#include <sstream>

namespace fs = std::filesystem;

namespace blunted {

DirectoryParser::DirectoryParser() {}

DirectoryParser::~DirectoryParser() {}

void DirectoryParser::Parse(std::filesystem::path path, const std::string& extension,
                            std::vector<std::string>& files, bool recurse) {
#ifdef __ANDROID__
  std::string fileListStr = file_to_string("asset_list.txt");
  if (!fileListStr.empty()) {
    std::istringstream stream(fileListStr);
    std::string line;
    std::string prefix = path.generic_string();
    while (!prefix.empty() && prefix.back() == '/') prefix.pop_back();
    std::string targetExt = "." + extension;

    while (std::getline(stream, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\n')) {
        line.pop_back();
      }
      if (line.empty()) continue;

      bool match = false;
      std::string rel;
      if (prefix.empty()) {
        match = true;
        rel = line;
      } else if (line.rfind(prefix + "/", 0) == 0) {
        match = true;
        rel = line.substr(prefix.size() + 1);
      }

      if (match) {
        if (!recurse && rel.find('/') != std::string::npos) {
          continue;
        }
        if (line.size() >= targetExt.size() &&
            line.compare(line.size() - targetExt.size(), targetExt.size(), targetExt) == 0) {
          files.push_back(line);
        }
      }
    }
    Log(e_Notice, "DirectoryParser", "Parse",
        "Found " + std::to_string(files.size()) + " files for " + path.generic_string());
    return;
  }
#endif

  if (!fs::exists(path) || !fs::is_directory(path)) {
    Log(e_Error, "DirectoryParser", "Parse",
        "Could not open directory " + path.string() + " for reading");
    return;
  }

  std::error_code ec;
  fs::directory_iterator dirIter(path, ec);
  if (ec) {
    Log(e_Error, "DirectoryParser", "Parse",
        "Could not iterate directory " + path.string() + ": " + ec.message());
    return;
  }
  fs::directory_iterator endIter;
  while (dirIter != endIter) {
    if (is_directory(dirIter->status())) {
      if (recurse) {
        std::filesystem::path thePath(path);
        thePath /= dirIter->path().filename();
        Parse(thePath, extension, files);
      }

    } else {
      std::filesystem::path thePath(path);
      thePath /= dirIter->path().filename();

      if (thePath.extension() == "." + extension) {
        // add to results
        // printf("adding %s\n", dirIter->path().filename().c_str());
        files.push_back(path.string() + "/" + thePath.filename().string());
      }
    }

    dirIter.increment(ec);
    if (ec) {
      Log(e_Error, "DirectoryParser", "Parse",
          "Could not continue iterating directory " + path.string() + ": " + ec.message());
      return;
    }
  }
}

}  // namespace blunted
