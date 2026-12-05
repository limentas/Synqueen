#pragma once

#include <cstddef>

namespace synqueen::utils {

class SecureString {
public:
  SecureString() = default;
  explicit SecureString(const char *str);
  SecureString(const SecureString &other);
  SecureString(SecureString &&other);
  ~SecureString();

  void resize(size_t s);
  void clear();

  inline size_t size() const { return sz; }
  inline const char *data() const { return buf; }

  SecureString &operator=(const SecureString &other) = delete;
  SecureString &operator=(SecureString &&other) = delete;

private:
  size_t sz = 0;
  char *buf = nullptr;
};

} // namespace synqueen::utils