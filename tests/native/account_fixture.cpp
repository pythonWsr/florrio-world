#include "core/json.hpp"
#include "store/guests.hpp"

#include <iostream>
#include <stdexcept>

// Offline fixture preparation only; not linked into either HTTP host.
int main(int argc, char** argv) {
  try {
    if (argc != 4) throw std::runtime_error("Expected database, username, password");
    florr::store::Guests guests(argv[1]);
    const auto account = guests.register_account(argv[2], argv[3]);
    if (!account.success) throw std::runtime_error(account.error);
    std::cout << "{\"username\":" << florr::core::quote_json(account.name)
              << ",\"token\":" << florr::core::quote_json(account.token)
              << ",\"url\":\"/?token=" << account.token << "\"}\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
