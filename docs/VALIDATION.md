# 소래포구 연안 침수 감시 에이전트

박승희 · 2026. 12. 24. · v4.0

## 실행 근거

## 1. 관측 근거와 시험 방법

보고서 3~4쪽과 발표 6~10쪽에 해당한다. data/replay.csv 40시점과 data/minute.csv 44시점에서 중복 5시점을 통합했다. 79시점 중 만조 전후 60분 밖의 오후 3개 시점을 제외했다. 제출 ZIP의 Source/data/kma_202408.tar.xz에 기상청 원문을 보관했다. 공개본의 make raw는 추출한 316개 값을 재생 입력과 대조한다. 보관본이 data/에 있으면 원문 해시 검사와 재추출을 수행한다. 23개 결측을 포함해 전부 일치했다. 조석표와 강수 원문은 각각 예측과 관측으로 구분한다.

## 2. 구현과 시연

| 발표 | 보고서 | 실행 근거 |
|---|---|---|
| 6~10쪽 | 3~5, 8쪽 | 자료 결합은 src/data.c, 최근 이력 선택은 src/engine.c와 src/policy.c |
| 11~12쪽 | 6~9쪽 | plan, acquire, evaluate, needs_more, enforce, interval |
| 13~15쪽 | 10~11쪽 | results/runs.json, Verification/study.c |
| 16~17쪽 | 9쪽 | tests/live_mock.c, tests/live_mock.mjs, results/live_mock.txt |
| 18~19쪽 | 11~12쪽 | results/compare.csv, Verification/observations.csv, results/orders.csv |
| 20~21쪽 | 13쪽 | Verification/conflict_case.c, Verification/synthetic.csv |
| 22~25쪽 | 3, 13~14쪽 | 현장조사 기록과 후속 연구 계획 |

## 3. 검증 기록

results/test.txt는 C 단위 검사, results/integration.txt는 결과 저장과 입력 누락 검사, results/browser.txt는 브라우저 동작과 실행 경로의 일치 검사다. results/verify_raw.txt에는 원문을 직접 대조한 결과가 있다. results/reproduce.txt는 make -s verify의 출력이다. 실시간 서비스에 인증 키를 보내지 않고 수행한 검증이다.

## 4. 후속 연구

인천과 소래포구 사이에서 관측한 14분은 2024년 8월 22일의 사례다. 통로 표고와 수위를 같은 기준면에서 측정하고 첫 침수 시각과 권고 시각을 대조해야 한다. 지반 변동, 해수면 장기 추세, 배수 여건의 영향과 관측 기록 충돌 시 병행 처리의 효과도 향후 검증 대상이다.
