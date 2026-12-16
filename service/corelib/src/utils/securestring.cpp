#include "utils/securestring.hpp"

#include "utils/exceptions.hpp"
#include "utils/uvheader.hpp"

namespace synqueen::utils {

SecureString::SecureString(const char *str) {
  if (str == nullptr) {
    buf = nullptr;
    sz = 0;
    return;
  }
  sz = std::strlen(str);
  buf = new char[sz];
  std::memcpy(buf, str, sz);
}

SecureString::SecureString(const char *str, size_t length) {
  if (str == nullptr) {
    buf = nullptr;
    sz = 0;
    return;
  }
  sz = length;
  buf = new char[sz];
  std::memcpy(buf, str, sz);
}

SecureString::SecureString(const SecureString &other) {
  if (other.buf == nullptr) {
    buf = nullptr;
    sz = 0;
    return;
  }
  sz = other.sz;
  buf = new char[sz];
  std::memcpy(buf, other.buf, sz);
}

SecureString::SecureString(SecureString &&other) {
  sz = other.sz;
  buf = other.buf;
  other.sz = 0;
  other.buf = nullptr;
}

SecureString::SecureString(std::string &&str) {
  sz = str.size();
  buf = new char[sz];
  std::memcpy(buf, str.data(), sz);
  str.replace(0, sz, sz, '\0');
  str.clear();
}

SecureString::~SecureString() { clear(); }

void SecureString::resize(size_t s) {
  if (s == sz)
    return;
  char *new_buf = new char[s];
  if (buf != nullptr) {
    std::memcpy(new_buf, buf, std::min(sz, s));
    clear();
  }
  sz = s;
  buf = new_buf;
}

void SecureString::clear() {
  if (buf == nullptr)
    return;
  std::fill_n(static_cast<volatile char *>(static_cast<void *>(buf)),
              sz * sizeof(char), '\0');
  delete[] buf;
  buf = nullptr;
  sz = 0;
}

SecureString &SecureString::operator=(const SecureString &other) {
  if (this == &other)
    return *this;
  clear();
  if (other.buf != nullptr) {
    sz = other.sz;
    buf = new char[sz];
    std::memcpy(buf, other.buf, sz);
  }
  return *this;
}

SecureString &SecureString::operator=(SecureString &&other) {
  if (this == &other)
    return *this;
  clear();
  sz = other.sz;
  buf = other.buf;
  other.sz = 0;
  other.buf = nullptr;
  return *this;
}

void SecureString::generateRandom(size_t length) {
  clear();
  uv_random_t rng;
  SecureString bytesString;
  bytesString.resize(length);
  auto result = uv_random(nullptr, &rng, bytesString.buf, length, 0, nullptr);
  if (result != 0) {
    throw SqException("Failed to generate random bytes");
  }

  // Now let's convert the random bytes to hex string representation
  sz = length * 2;
  buf = new char[sz];
  static const auto hexChars = "0123456789abcdef";
  for (auto i = 0; i < length; ++i) {
    unsigned char c = static_cast<unsigned char>(bytesString.buf[i]);
    buf[i * 2] = hexChars[(c >> 4) & 0xF];
    buf[i * 2 + 1] = hexChars[c & 0xF];
  }
}

} // namespace synqueen::utils
