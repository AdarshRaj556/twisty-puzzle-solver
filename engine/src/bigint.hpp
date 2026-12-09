#pragma once

#include <string>
#include <vector>

class BigNumber {
public:
    BigNumber();
    void multiplyBy(unsigned int factor);
    std::string toString() const;
    bool isAtMost(unsigned long long limit) const;

private:
    std::vector<unsigned int> parts;
};
