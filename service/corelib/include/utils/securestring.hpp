#pragma once

#include <cstddef>
#include <string>

namespace synqueen::utils {

class SecureString {
public:
  SecureString() = default;
  explicit SecureString(const char *str);
  SecureString(const char *str, size_t length);
  SecureString(const SecureString &other);
  SecureString(SecureString &&other);
  SecureString(std::string &&str);
  ~SecureString();

  void resize(size_t s);
  void clear();

  inline size_t size() const { return sz; }
  inline const char *data() const { return buf; }

  SecureString &operator=(const SecureString &other);
  SecureString &operator=(SecureString &&other);

  void generateRandom(size_t length);

private:
  size_t sz = 0;
  char *buf = nullptr;
};

} // namespace synqueen::utils