cd $SRC/libconfig

mkdir -p build
cmake -S . -B build \
        -DBUILD_FUZZERS=On \
        -DCMAKE_C_COMPILER_WORKS=1 \
        -DCMAKE_CXX_COMPILER_WORKS=1 \
        -DBUILD_SHARED_LIBS=Off \
        -DBUILD_TESTS=Off \
        -DBUILD_EXAMPLES=Off \
    && cmake --build build --target install

# Prepare corpora
zip -q $OUT/config_read_fuzzer_seed_corpus.zip fuzz/corpus/*

# Seeds and dictionary for config_api_fuzzer: four option bytes followed by
# a configuration from the test data (inputs larger than 4 KiB are ignored
# by the fuzzer, so they are skipped here).
mkdir -p $WORK/config_api_seeds
for f in tests/testdata/*.cfg examples/c/example.cfg; do
    grep -q '@include' "$f" && continue
    [ "$(wc -c < "$f")" -le 4096 ] || continue
    { printf '\000\000\006\002'; cat "$f"; } > "$WORK/config_api_seeds/$(basename "$f")"
done
zip -q -j $OUT/config_api_fuzzer_seed_corpus.zip $WORK/config_api_seeds/*
cp fuzz/config_api_fuzzer.dict $OUT/
