#include "bigint.hpp"

static const unsigned int BASE = 1000000000;

BigNumber::BigNumber() {
    parts.push_back(1);
}

void BigNumber::multiplyBy(unsigned int factor) {
    unsigned long long carry = 0;
    for (size_t i = 0; i < parts.size(); i++) {
        unsigned long long value = (unsigned long long)parts[i] * factor + carry;
        parts[i] = (unsigned int)(value % BASE);
        carry = value / BASE;
    }
    while (carry > 0) {
        parts.push_back((unsigned int)(carry % BASE));
        carry = carry / BASE;
    }
}

std::string BigNumber::toString() const {
    std::string result = std::to_string(parts.back());
    for (int i = (int)parts.size() - 2; i >= 0; i--) {
        std::string piece = std::to_string(parts[i]);
        result += std::string(9 - piece.size(), '0') + piece;
    }
    return result;
}

bool BigNumber::isAtMost(unsigned long long limit) const {
    if (parts.size() > 3) {
        return false;
    }
    unsigned __int128 value = 0;
    for (int i = (int)parts.size() - 1; i >= 0; i--) {
        value = value * BASE + parts[i];
    }
    return value <= limit;
}
