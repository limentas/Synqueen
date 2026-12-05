#include "utils/securestring.hpp"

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

} // namespace synqueen::utils
