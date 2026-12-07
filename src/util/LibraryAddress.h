#pragma once

#include <string>

// The BookOrbit library's address as people type it, and the catalog link the reader stores for it.
// People type an address ("books.example.com"); the reader saves the catalog link
// "<origin>/api/v1/opds" in OpdsServerStore, the form BookOrbitLink::account() looks for.
// No Arduino here, so it is host-tested (test/library_address).
namespace LibraryAddress {

inline constexpr const char* kCatalogPath = "/api/v1/opds";

// "books.example.com", "https://books.example.com/", or a link copied from BookOrbit
// ("https://books.example.com/api/v1/opds/...") all give "https://books.example.com". A path that
// is not BookOrbit's own stays, for a library served under one ("https://example.com/books").
// Empty when the text cannot be an address: blank, "https://" alone, spaces inside, no host, or a
// scheme other than http/https.
std::string originFromTyped(const std::string& typed);

// origin + kCatalogPath.
std::string catalogUrl(const std::string& origin);

// True for a saved catalog link that points at BookOrbit (the BookOrbitLink::account() rule).
bool isLibraryUrl(const std::string& url);

// The origin part of a saved catalog link, no trailing slash; the link itself when it is not
// BookOrbit's.
std::string originOf(const std::string& url);

}  // namespace LibraryAddress
