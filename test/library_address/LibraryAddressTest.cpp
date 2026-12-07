#include <gtest/gtest.h>

#include "util/LibraryAddress.h"

using LibraryAddress::catalogUrl;
using LibraryAddress::isLibraryUrl;
using LibraryAddress::originFromTyped;
using LibraryAddress::originOf;

TEST(LibraryAddress, BareHostGetsHttps) {
  EXPECT_EQ(originFromTyped("books.example.com"), "https://books.example.com");
}

TEST(LibraryAddress, KeepsHttpWhenTyped) {
  EXPECT_EQ(originFromTyped("http://192.168.1.10:6060"), "http://192.168.1.10:6060");
}

TEST(LibraryAddress, TrimsSpacesAndTrailingSlashes) {
  EXPECT_EQ(originFromTyped("  https://books.example.com//  "), "https://books.example.com");
}

TEST(LibraryAddress, CapitalisedSchemeFromKeyboard) {
  EXPECT_EQ(originFromTyped("Https://books.example.com"), "https://books.example.com");
}

TEST(LibraryAddress, RepairsMissingSlash) {
  EXPECT_EQ(originFromTyped("https:/books.example.com"), "https://books.example.com");
}

TEST(LibraryAddress, CopiedCatalogLinkEndsAtOrigin) {
  EXPECT_EQ(originFromTyped("https://books.example.com/api/v1/opds"), "https://books.example.com");
  EXPECT_EQ(originFromTyped("https://books.example.com/api/v1/opds/catalog?page=2"), "https://books.example.com");
}

TEST(LibraryAddress, DropsQueryAndFragment) {
  EXPECT_EQ(originFromTyped("https://books.example.com/?x=1#top"), "https://books.example.com");
}

TEST(LibraryAddress, KeepsSubPath) {
  EXPECT_EQ(originFromTyped("https://example.com/books/"), "https://example.com/books");
  EXPECT_EQ(originFromTyped("https://example.com/books/api/v1/opds"), "https://example.com/books");
}

TEST(LibraryAddress, RejectsWhatIsNotAnAddress) {
  EXPECT_EQ(originFromTyped(""), "");
  EXPECT_EQ(originFromTyped("   "), "");
  EXPECT_EQ(originFromTyped("https://"), "");
  EXPECT_EQ(originFromTyped("http://"), "");
  EXPECT_EQ(originFromTyped("books example.com"), "");
  EXPECT_EQ(originFromTyped("ftp://books.example.com"), "");
}

TEST(LibraryAddress, CatalogUrlRoundTrip) {
  const std::string url = catalogUrl("https://books.example.com");
  EXPECT_EQ(url, "https://books.example.com/api/v1/opds");
  EXPECT_TRUE(isLibraryUrl(url));
  EXPECT_EQ(originOf(url), "https://books.example.com");
}

TEST(LibraryAddress, OtherCatalogsAreNotTheLibrary) {
  EXPECT_FALSE(isLibraryUrl("https://catalog.example.org/opds"));
  EXPECT_EQ(originOf("https://catalog.example.org/opds"), "https://catalog.example.org/opds");
}

TEST(LibraryAddress, OriginOfDropsSlashBeforeCatalogPath) {
  EXPECT_EQ(originOf("https://books.example.com//api/v1/opds"), "https://books.example.com");
}
