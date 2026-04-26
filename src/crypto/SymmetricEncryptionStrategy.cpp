#include "crypto/SymmetricEncryptionStrategy.hpp"

namespace chat {

std::string SymmetricEncryptionStrategy::encrypt(const std::string& plainText) const {
    return plainText;
}

std::string SymmetricEncryptionStrategy::decrypt(const std::string& cipherText) const {
    return cipherText;
}

}
