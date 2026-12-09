#pragma once

#include <string>
#include <vector>

struct Letter {
    int move;
    int exponent;
};

typedef std::vector<Letter> Word;

int normalizeExponent(int exponent, int order);
Word invertWord(const Word& word);
Word joinWords(const Word& first, const Word& second, const std::vector<int>& orders);
void appendLetterMerged(Word& word, int move, int amount, const std::vector<int>& orders);
std::string letterToText(const Letter& letter, const std::vector<std::string>& names);
std::vector<std::string> wordToTokens(const Word& word, const std::vector<std::string>& names);
std::string wordToText(const Word& word, const std::vector<std::string>& names);
