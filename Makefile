CC ?= cc
ZIG ?= zig
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -Isrc -Ivendor/cjson
CORE = src/policy.c src/data.c src/engine.c src/adapter.c src/net.c src/record.c vendor/cjson/cJSON.c
APP = $(CORE) src/server.c src/main.c
all: bin/sorae
bin:
	mkdir -p bin
bin/sorae bin/unit bin/verify_aws bin/feedback_test bin/check_sorae bin/conflict_case bin/study: | bin
bin/sorae: $(APP) src/agent.h
	$(CC) $(CFLAGS) $(APP) -lcurl -lm -o $@
windows: | bin
	$(ZIG) cc -target x86_64-windows-gnu $(CFLAGS) -s $(APP) -lwinhttp -lws2_32 -o bin/Sorae.exe
wasm:
	$(ZIG) cc -target wasm32-freestanding -std=c11 -Oz -nostdlib -Wl,--no-entry -Wl,--export=choose -Wl,--export=needs_more -Wl,--export=trigger -Wl,--export=enforce -Wl,--export=interval -Wl,--export=action -Wl,--export=accept_outcome -s src/policy.c -o web/policy.wasm
bin/unit: tests/unit.c $(CORE) src/agent.h
	$(CC) $(CFLAGS) tests/unit.c $(CORE) -lcurl -lm -o bin/unit
test: bin/sorae bin/unit
	KMA_AUTH_KEY=unit-key KHOA_SERVICE_KEY=unit-key OPENAI_API_KEY=unit-key ./bin/unit
	./bin/sorae --compare
	./bin/sorae --export > results/runs.json
start: test
	node web/build.mjs
ui: start
	mkdir -p assets
	node tests/browser.mjs
.PHONY: all windows wasm test start ui
bin/verify_aws: tests/verify_aws.c
	$(CC) $(CFLAGS) $< -o $@
bin/feedback_test: tests/feedback.c $(CORE)
	$(CC) $(CFLAGS) tests/feedback.c $(CORE) -lcurl -lm -o $@

REVIEW = src/policy.c src/data.c src/engine.c src/adapter.c src/record.c vendor/cjson/cJSON.c
bin/check_sorae: Verification/check_sorae.c $(REVIEW) src/agent.h
	$(CC) $(CFLAGS) $< $(REVIEW) -lm -o $@
bin/conflict_case: Verification/conflict_case.c $(REVIEW) src/agent.h
	$(CC) $(CFLAGS) $< $(REVIEW) -lm -o $@
bin/study: Verification/study.c $(REVIEW) src/agent.h
	$(CC) $(CFLAGS) $< $(REVIEW) -lm -o $@
audit: bin/check_sorae bin/conflict_case bin/study
	bin/check_sorae memory > results/observations.csv
	cmp results/observations.csv Verification/observations.csv
	bin/check_sorae synthetic > results/synthetic.csv
	cmp results/synthetic.csv Verification/synthetic.csv
	bin/conflict_case
	bin/study
REPRO = bin/scenarios bin/verify_aws bin/sorae bin/unit bin/feedback_test bin/check_sorae bin/conflict_case bin/study
raw: bin/verify_aws
	sh Verification/reproduce.sh online raw
verify: $(REPRO)
	sh Verification/reproduce.sh online full
offline: $(REPRO)
	sh Verification/reproduce.sh offline full
check-repro: $(REPRO)
	sh tests/repro_checks.sh
.PHONY: offline check-repro
demo: bin/sorae
	node web/build.mjs
	mkdir -p assets
	node tests/browser.mjs
	node tests/live_mock.mjs
	node tests/entry.mjs
.PHONY: audit raw verify demo

# Mock transport and clock, never link the network implementation for these two trials.
bin/scenarios: Verification/scenarios.c tests/live_mock.c $(REVIEW) src/agent.h | bin
	$(CC) $(CFLAGS) Verification/scenarios.c tests/live_mock.c $(REVIEW) -Wl,--wrap=time -lm -o $@
