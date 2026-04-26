#include "crypto/AsymmetricEncryptionStrategy.hpp"

namespace chat {

std::string AsymmetricEncryptionStrategy::encrypt(const std::string& plainText) const {
    return plainText;
}

std::string AsymmetricEncryptionStrategy::decrypt(const std::string& cipherText) const {
    return cipherText;
}

} 
