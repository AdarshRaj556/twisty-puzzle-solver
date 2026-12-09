#include "word.hpp"

int normalizeExponent(int exponent, int order) {
    if (order <= 1) {
        return 0;
    }
    int result = ((exponent % order) + order) % order;
    if (result * 2 > order) {
        result = result - order;
    }
    return result;
}

Word invertWord(const Word& word) {
    Word result;
    for (int i = (int)word.size() - 1; i >= 0; i--) {
        Letter letter;
        letter.move = word[i].move;
        letter.exponent = -word[i].exponent;
        result.push_back(letter);
    }
    return result;
}

Word joinWords(const Word& first, const Word& second, const std::vector<int>& orders) {
    Word result = first;
    for (size_t i = 0; i < second.size(); i++) {
        const Letter& letter = second[i];
        if (!result.empty() && result.back().move == letter.move) {
            int exponent = normalizeExponent(result.back().exponent + letter.exponent, orders[letter.move]);
            result.pop_back();
            if (exponent != 0) {
                Letter merged;
                merged.move = letter.move;
                merged.exponent = exponent;
                result.push_back(merged);
            }
        } else {
            result.push_back(letter);
        }
    }
    return result;
}

std::string letterToText(const Letter& letter, const std::vector<std::string>& names) {
    std::string text = names[letter.move];
    int amount = letter.exponent;
    if (amount < 0) {
        text += "'";
        amount = -amount;
    }
    if (amount > 1) {
        text += std::to_string(amount);
    }
    return text;
}

std::vector<std::string> wordToTokens(const Word& word, const std::vector<std::string>& names) {
    std::vector<std::string> tokens;
    for (size_t i = 0; i < word.size(); i++) {
        tokens.push_back(letterToText(word[i], names));
    }
    return tokens;
}

std::string wordToText(const Word& word, const std::vector<std::string>& names) {
    std::string text;
    for (size_t i = 0; i < word.size(); i++) {
        if (i > 0) {
            text += " ";
        }
        text += letterToText(word[i], names);
    }
    return text;
}

void appendLetterMerged(Word& word, int move, int amount, const std::vector<int>& orders) {
    if (!word.empty() && word.back().move == move) {
        int exponent = normalizeExponent(word.back().exponent + amount, orders[move]);
        word.pop_back();
        if (exponent != 0) {
            Letter merged;
            merged.move = move;
            merged.exponent = exponent;
            word.push_back(merged);
        }
    } else {
        Letter letter;
        letter.move = move;
        letter.exponent = amount;
        word.push_back(letter);
    }
}
