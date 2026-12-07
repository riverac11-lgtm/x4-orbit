#include "LibraryAddress.h"

#include <algorithm>
#include <cctype>

#include "UrlUtils.h"

namespace LibraryAddress {

namespace {
bool isSpace(const unsigned char c) { return std::isspace(c) != 0; }

std::string trimmed(const std::string& text) {
  size_t begin = 0;
  size_t end = text.size();
  while (begin < end && isSpace(static_cast<unsigned char>(text[begin]))) begin++;
  while (end > begin && isSpace(static_cast<unsigned char>(text[end - 1]))) end--;
  return text.substr(begin, end - begin);
}

void dropTrailingSlashes(std::string& text) {
  while (!text.empty() && text.back() == '/') text.pop_back();
}
}  // namespace

std::string originFromTyped(const std::string& typed) {
  std::string text = trimmed(typed);
  if (text.empty() || std::any_of(text.begin(), text.end(), [](char c) { return isSpace(c); })) return {};

  text = UrlUtils::repairSchemeSeparator(text);
  const size_t schemeEnd = text.find("://");
  if (schemeEnd == std::string::npos) {
    text = "https://" + text;
  } else {
    // Keyboards capitalise the first letter: "Https://..." is still https.
    std::transform(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(schemeEnd), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  }
  if (text.rfind("http://", 0) != 0 && text.rfind("https://", 0) != 0) return {};
  if (UrlUtils::extractHostname(text).empty()) return {};

  // A query or fragment is never part of the address.
  const size_t hostStart = text.find("://") + 3;
  const size_t extra = text.find_first_of("?#", hostStart);
  if (extra != std::string::npos) text.erase(extra);
  // A link copied from BookOrbit (the catalog, or any of its other /api/ pages) ends at the origin.
  const size_t api = text.find("/api/", hostStart);
  if (api != std::string::npos) text.erase(api);
  dropTrailingSlashes(text);
  if (UrlUtils::extractHostname(text).empty()) return {};
  return text;
}

std::string catalogUrl(const std::string& origin) { return origin + kCatalogPath; }

bool isLibraryUrl(const std::string& url) { return url.find(kCatalogPath) != std::string::npos; }

std::string originOf(const std::string& url) {
  const size_t at = url.find(kCatalogPath);
  if (at == std::string::npos) return url;
  std::string origin = url.substr(0, at);
  dropTrailingSlashes(origin);
  return origin;
}

}  // namespace LibraryAddress
