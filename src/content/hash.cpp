#include "content/hash.hpp"

#include <array>
#include <bit>
#include <iomanip>
#include <sstream>
#include <vector>

namespace sml::content {
namespace {

void append_size(std::vector<std::uint8_t>& message, std::uint64_t bit_count) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        message.push_back(static_cast<std::uint8_t>(bit_count >> static_cast<unsigned int>(shift)));
    }
}

std::vector<std::uint8_t> padded_message(std::span<const std::uint8_t> bytes) {
    std::vector<std::uint8_t> message(bytes.begin(), bytes.end());
    const std::uint64_t bit_count = static_cast<std::uint64_t>(message.size()) * 8U;
    message.push_back(0x80U);
    while (message.size() % 64U != 56U)
        message.push_back(0);
    append_size(message, bit_count);
    return message;
}

std::uint32_t big_endian_word(std::span<const std::uint8_t> bytes, std::size_t offset) {
    return (static_cast<std::uint32_t>(bytes[offset]) << 24U) |
           (static_cast<std::uint32_t>(bytes[offset + 1U]) << 16U) |
           (static_cast<std::uint32_t>(bytes[offset + 2U]) << 8U) |
           static_cast<std::uint32_t>(bytes[offset + 3U]);
}

std::string hex_words(std::span<const std::uint32_t> words) {
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (const std::uint32_t word : words)
        output << std::setw(8) << word;
    return output.str();
}

void process_sha1_block(std::array<std::uint32_t, 5>& hash, std::span<const std::uint8_t> message,
                        std::size_t block) {
    std::array<std::uint32_t, 80> words{};
    for (std::size_t index = 0; index < 16; ++index)
        words[index] = big_endian_word(message, block + index * 4U);
    for (std::size_t index = 16; index < words.size(); ++index) {
        words[index] = std::rotl(
            words[index - 3U] ^ words[index - 8U] ^ words[index - 14U] ^ words[index - 16U], 1);
    }

    std::uint32_t a = hash[0];
    std::uint32_t b = hash[1];
    std::uint32_t c = hash[2];
    std::uint32_t d = hash[3];
    std::uint32_t e = hash[4];

    for (std::size_t index = 0; index < words.size(); ++index) {
        std::uint32_t function = 0;
        std::uint32_t constant = 0;
        if (index < 20U) {
            function = (b & c) | ((~b) & d);
            constant = 0x5A827999U;
        } else if (index < 40U) {
            function = b ^ c ^ d;
            constant = 0x6ED9EBA1U;
        } else if (index < 60U) {
            function = (b & c) | (b & d) | (c & d);
            constant = 0x8F1BBCDCU;
        } else {
            function = b ^ c ^ d;
            constant = 0xCA62C1D6U;
        }

        const std::uint32_t temporary = std::rotl(a, 5) + function + e + constant + words[index];
        e = d;
        d = c;
        c = std::rotl(b, 30);
        b = a;
        a = temporary;
    }

    hash[0] += a;
    hash[1] += b;
    hash[2] += c;
    hash[3] += d;
    hash[4] += e;
}

constexpr std::array<std::uint32_t, 64> sha256_constants{{
    0x428A2F98U, 0x71374491U, 0xB5C0FBCFU, 0xE9B5DBA5U, 0x3956C25BU, 0x59F111F1U, 0x923F82A4U,
    0xAB1C5ED5U, 0xD807AA98U, 0x12835B01U, 0x243185BEU, 0x550C7DC3U, 0x72BE5D74U, 0x80DEB1FEU,
    0x9BDC06A7U, 0xC19BF174U, 0xE49B69C1U, 0xEFBE4786U, 0x0FC19DC6U, 0x240CA1CCU, 0x2DE92C6FU,
    0x4A7484AAU, 0x5CB0A9DCU, 0x76F988DAU, 0x983E5152U, 0xA831C66DU, 0xB00327C8U, 0xBF597FC7U,
    0xC6E00BF3U, 0xD5A79147U, 0x06CA6351U, 0x14292967U, 0x27B70A85U, 0x2E1B2138U, 0x4D2C6DFCU,
    0x53380D13U, 0x650A7354U, 0x766A0ABBU, 0x81C2C92EU, 0x92722C85U, 0xA2BFE8A1U, 0xA81A664BU,
    0xC24B8B70U, 0xC76C51A3U, 0xD192E819U, 0xD6990624U, 0xF40E3585U, 0x106AA070U, 0x19A4C116U,
    0x1E376C08U, 0x2748774CU, 0x34B0BCB5U, 0x391C0CB3U, 0x4ED8AA4AU, 0x5B9CCA4FU, 0x682E6FF3U,
    0x748F82EEU, 0x78A5636FU, 0x84C87814U, 0x8CC70208U, 0x90BEFFFAU, 0xA4506CEBU, 0xBEF9A3F7U,
    0xC67178F2U,
}};

void process_sha256_block(std::array<std::uint32_t, 8>& hash, std::span<const std::uint8_t> message,
                          std::size_t block) {
    std::array<std::uint32_t, 64> words{};
    for (std::size_t index = 0; index < 16; ++index)
        words[index] = big_endian_word(message, block + index * 4U);
    for (std::size_t index = 16; index < words.size(); ++index) {
        const std::uint32_t a = words[index - 15U];
        const std::uint32_t b = words[index - 2U];
        const std::uint32_t sigma0 = std::rotr(a, 7) ^ std::rotr(a, 18) ^ (a >> 3U);
        const std::uint32_t sigma1 = std::rotr(b, 17) ^ std::rotr(b, 19) ^ (b >> 10U);
        words[index] = words[index - 16U] + sigma0 + words[index - 7U] + sigma1;
    }

    std::uint32_t a = hash[0];
    std::uint32_t b = hash[1];
    std::uint32_t c = hash[2];
    std::uint32_t d = hash[3];
    std::uint32_t e = hash[4];
    std::uint32_t f = hash[5];
    std::uint32_t g = hash[6];
    std::uint32_t h = hash[7];

    for (std::size_t index = 0; index < words.size(); ++index) {
        const std::uint32_t sum1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const std::uint32_t choice = (e & f) ^ ((~e) & g);
        const std::uint32_t temporary1 = h + sum1 + choice + sha256_constants[index] + words[index];
        const std::uint32_t sum0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t temporary2 = sum0 + majority;

        h = g;
        g = f;
        f = e;
        e = d + temporary1;
        d = c;
        c = b;
        b = a;
        a = temporary1 + temporary2;
    }

    hash[0] += a;
    hash[1] += b;
    hash[2] += c;
    hash[3] += d;
    hash[4] += e;
    hash[5] += f;
    hash[6] += g;
    hash[7] += h;
}

} // namespace

std::string sha1(std::span<const std::uint8_t> bytes) {
    const std::vector<std::uint8_t> message = padded_message(bytes);
    std::array<std::uint32_t, 5> hash{{
        0x67452301U,
        0xEFCDAB89U,
        0x98BADCFEU,
        0x10325476U,
        0xC3D2E1F0U,
    }};
    for (std::size_t block = 0; block < message.size(); block += 64U)
        process_sha1_block(hash, message, block);
    return hex_words(hash);
}

std::string sha256(std::span<const std::uint8_t> bytes) {
    const std::vector<std::uint8_t> message = padded_message(bytes);
    std::array<std::uint32_t, 8> hash{{
        0x6A09E667U,
        0xBB67AE85U,
        0x3C6EF372U,
        0xA54FF53AU,
        0x510E527FU,
        0x9B05688CU,
        0x1F83D9ABU,
        0x5BE0CD19U,
    }};
    for (std::size_t block = 0; block < message.size(); block += 64U)
        process_sha256_block(hash, message, block);
    return hex_words(hash);
}

} // namespace sml::content
