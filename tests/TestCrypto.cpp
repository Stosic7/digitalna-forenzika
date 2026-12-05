#include "TestFramework.h"
#include "TestHelpers.h"

#include <set>

#include "crypto/Crc32.h"
#include "crypto/KeyDerivation.h"
#include "crypto/RandomGenerator.h"
#include "crypto/Sha256.h"

using namespace veo;

namespace {

std::string hashText(const std::string& text) {
    Digest digest = sha256(test::textBytes(text));
    return toHex(digest.data(), digest.size());
}

std::string hexOf(const Digest& digest) {
    return toHex(digest.data(), digest.size());
}

}

// poznata kontrolna vrednost za CRC32
TEST(crc32KnownValues) {
    CHECK(computeCrc32(test::textBytes("123456789")) == 0xCBF43926u);
    CHECK(computeCrc32(ByteArray()) == 0u);
    CHECK(computeCrc32(test::textBytes("The quick brown fox jumps over the lazy dog")) == 0x414FA339u);
}

TEST(crc32DetectsSingleBitChange) {
    ByteArray data = test::randomBytes(500, "crc");
    uint32_t before = computeCrc32(data);
    data[250] ^= 0x04;
    CHECK(computeCrc32(data) != before);
}

// vektori iz standarda FIPS 180
TEST(sha256KnownValues) {
    CHECK(hashText("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hashText("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hashText("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
        "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(hashText(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(sha256WorksInPieces) {
    ByteArray data = test::randomBytes(1000, "delovi");
    Sha256 hasher;
    hasher.update(data.data(), 1);
    hasher.update(data.data() + 1, 62);
    hasher.update(data.data() + 63, 130);
    hasher.update(data.data() + 193, 807);
    CHECK(hasher.finish() == sha256(data));
}

// duzine oko granice bloka
TEST(sha256BlockBoundaries) {
    CHECK(hashText(std::string(55, 'a')) == "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
    CHECK(hashText(std::string(56, 'a')) == "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
    CHECK(hashText(std::string(64, 'a')) == "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
}

// vektori iz dokumenta RFC 4231
TEST(hmacKnownValues) {
    ByteArray firstKey(20, 0x0b);
    CHECK(hexOf(hmacSha256(firstKey, test::textBytes("Hi There"))) ==
        "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
    CHECK(hexOf(hmacSha256(test::textBytes("Jefe"), test::textBytes("what do ya want for nothing?"))) ==
        "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    ByteArray longKey(131, 0xaa);
    CHECK(hexOf(hmacSha256(longKey, test::textBytes("Test Using Larger Than Block-Size Key - Hash Key First"))) ==
        "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

// vektori iz dokumenta RFC 7914
TEST(pbkdf2KnownValues) {
    ByteArray firstKey = pbkdf2HmacSha256("passwd", test::textBytes("salt"), 1, 64);
    CHECK(toHex(firstKey.data(), firstKey.size()) ==
        "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
        "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783");

    ByteArray secondKey = pbkdf2HmacSha256("password", test::textBytes("salt"), 2, 32);
    CHECK(toHex(secondKey.data(), secondKey.size()) == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");

    ByteArray thirdKey = pbkdf2HmacSha256("password", test::textBytes("salt"), 4096, 32);
    CHECK(toHex(thirdKey.data(), thirdKey.size()) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");

    CHECK_THROWS(pbkdf2HmacSha256("x", test::textBytes("salt"), 0, 32), "iteracija");
}

TEST(generatorIsDeterministic) {
    ByteArray key = test::textBytes("isti kljuc");
    RandomGenerator first(key, 1);
    RandomGenerator second(key, 1);
    RandomGenerator otherStream(key, 2);
    bool streamsDiffer = false;
    for (int i = 0; i < 200; i++) {
        uint8_t value = first.nextByte();
        CHECK(value == second.nextByte());
        if (value != otherStream.nextByte()) {
            streamsDiffer = true;
        }
    }
    CHECK(streamsDiffer);
}

// prvi blok mora biti hes ulaza
TEST(generatorMatchesDefinition) {
    ByteArray key = test::textBytes("kljuc");
    ByteArray input = key;
    input.push_back(7);
    input.insert(input.end(), 8, 0);
    Digest expected = sha256(input);
    RandomGenerator generator(key, 7);
    for (size_t i = 0; i < expected.size(); i++) {
        CHECK(generator.nextByte() == expected[i]);
    }
}

TEST(generatorBoundedValuesAreUniform) {
    RandomGenerator generator(test::textBytes("ravnomernost"), 1);
    int counts[10] = {0};
    for (int i = 0; i < 20000; i++) {
        uint32_t value = generator.nextBelow(10);
        CHECK(value < 10);
        counts[value]++;
    }
    for (int i = 0; i < 10; i++) {
        CHECK(counts[i] > 1800);
        CHECK(counts[i] < 2200);
    }
    CHECK(generator.nextBelow(1) == 0);
    CHECK_THROWS(generator.nextBelow(0), "granica");
}
