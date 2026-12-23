# 소래포구 연안 침수 감시 에이전트

박승희 · 컴퓨터공학특강 V · 2026. 12. 24. · **v4.0**

소래출장소 앞 통로를 언제 점검해야 할까? 2024년 8월 22일 시흥 관측소의 직전 한 시간 강수량은 세 촬영 시각 모두 0 mm였지만, 만조 때 통로가 잠겨 있었다. 이 프로그램은 인천의 만조 예보와 네 관측소의 강수 기록을 읽어 추가 조회 지점을 선택하고 담당자에게 현장 점검 여부와 재조회 간격을 제안한다.

## 보고서의 실험을 다시 실행하려면

[**소스 ZIP 다운로드**](https://github.com/realbabbo/Sorae-Coastal-Flood-Monitoring-Agent/archive/refs/heads/main.zip) 후 압축을 푼다. Linux 또는 Windows의 WSL에서 Makefile이 있는 폴더로 이동해 아래 명령을 실행한다. 개발 도구 준비는 2절에 있다.

```sh
make -s verify
```

**다른 제출 파일과 API 키는 필요 없다.** 처음에는 인터넷으로 기상청 매분 표 79개를 받는다. 프로그램은 원문 해시와 시각을 확인하고, 네 관측소의 직전 60분 강수량 316개를 다시 읽어 실험 입력을 만든다. 저장된 실험 결과와 새 결과를 대조한 후 마지막에 `PASS online full`이 표시된다.

| 검증 순서 | 정상 실행 시 확인할 내용 | 기록 |
| --- | --- | --- |
| 원문 검증 | HTML 79/79 일치, 강수 기록 316/316 일치, 결측 23개 포함 | [원문 검사](results/verify_raw.txt) |
| 입력 재생성 | 기본 40 + 추가 44 − 중복 5 = 79시점, 집중 감시 대상 76시점 | [추출·재구성 코드](tests/verify_aws.c) |
| 관측 실험 | 권고 76/76 일치, 지점별 조회 304 → 246회 | [시점별 대조](results/compare.csv) |
| 이력과 한계 | 이력 초기화 시 35개 순서 변경, 합성 입력 12,960건 중 권고 차이 580건 | [전체 실행 기록](results/reproduce.txt) |

인터넷을 사용할 수 없으면 `make -s offline`으로 [기상청 강수 기록](data/aws_precip.csv)부터 재계산한다. 이때 웹페이지 원문은 검사하지 않는다. [상세 검증 절차](docs/VALIDATION.md) · [출처 및 이용 조건](docs/DATA.md)

## 코드와 검증 결과 바로 보기

| 확인할 내용 | 소스 코드 | 실행 근거 |
| --- | --- | --- |
| 최근 15분의 기록으로 다음 관측소 선택 | [관측과 계획](src/engine.c) | [이력 유지와 초기화 대조](Verification/observations.csv) |
| 조회 종료 조건과 점검 우선순위 | [판단 함수](src/policy.c) | [06:44와 06:45 재현](Verification/study.c) |
| 76개 시점의 전수 조회와 선택 조회 | [비교 실험](src/main.c) | [시점별 결과](results/compare.csv) |
| 신현동의 상충 기록을 놓치는 사례 | [반례 재현](Verification/conflict_case.c) | [합성 입력 교차표](Verification/synthetic.csv) |
| LLM 모의 응답, 담당자 입력, 통신 실패 | [모의 시험](tests/live_mock.c) | [시험 기록](results/live_mock.txt) |

8월 23일 인천 예측 고조위는 952 cm였다. **06:44**에는 송도 한 곳만 강수 기준을 충족해 네 곳을 확인한 뒤 재확인을 권했다. **06:45**에는 시흥도 0.5 mm에 도달했다. 두 지점에서 조회를 끝내고 우선점검을 권했다.

두 방식의 권고는 저장 자료 76개 시점 모두 일치했고, 관측소 조회 횟수는 **304회에서 246회로 58회(19.08%) 줄었다.** 합성 시험에서는 12,960건 중 580건에서 차이가 났다. 이 실험은 관측값을 조회하는 방법을 비교한 것으로 실제 침수 탐지율은 측정하지 않았다.

[실행 기록](results/reproduce.txt) · [발표와 보고서의 근거](docs/VALIDATION.md) · [합성 사례 해설](Verification/REVIEW.md)

**강수 관측자료 출처**는 기상청(2024), [지상(방재, AWS) 기상관측자료](https://www.data.go.kr/data/15043647/fileData.do)다. 신현동(367)은 경기도가 설치한 관측소로 경기도와 기상청이 자료를 공동활용한다. 관측자료의 권리는 기상청과 해당 제공기관에 있다. 공공데이터포털은 공공누리 제1유형(출처 표시)과 제3자 저작권 표시를 함께 안내한다. [기상청 저작권 정책](https://www.weather.go.kr/kma/guide/copyright.jsp)을 고려해 웹페이지 전체는 배포하지 않는다. 현장 사진은 [자료집 123~125쪽](https://www.ii.re.kr/storage/data/2026/01/22/DATA_ATTACH_1769069829900.pdf#page=123)에서 확인할 수 있다.

## 1. 브라우저에서 실행

1. [제출 저장소](https://github.com/realbabbo/Sorae-Coastal-Flood-Monitoring-Agent)에서 **Code → Download ZIP**을 누른 뒤 압축을 푼다. 제출 묶음에서는 Source 폴더를 연다.
2. **START.html**을 Chrome 또는 Edge로 연다. 인터넷 연결, API 키, 설치 과정이 필요 없다. GitHub의 파일 미리보기에서는 실행되지 않는다.
3. **AUTO DEMO → START**를 누른다. 현장 기록과 실행 과정을 볼 수 있다. **STEP BY STEP**으로 전환한 뒤 왼쪽 항목을 선택하면 위쪽에 해당 C 함수, 아래쪽에 해당 입력과 결과가 표시된다.
4. 입력에서 8월 23일 **06:44**와 **06:45**를 차례로 고르고 **대응 의사결정**을 선택한다. 재확인에서 우선점검으로 전환되는 과정은 발표 13~15쪽과 같다.
5. **모의 API** 입력에서는 관찰 유지 제안을 받더라도 에이전트가 우선점검을 권하는지 확인한다. 외부 서비스가 호출되지 않는다.

화면에는 C 프로그램에서 내보낸 기록과 소스, 현장 기록, WebAssembly가 포함되어 있다. 브라우저는 같은 C 판단 함수를 WebAssembly로 다시 실행해 결과를 확인한다. 이 화면은 개별 입력을 선택하는 검증용이다. 발표 순서에 맞춘 4분 53초 동영상과 자동 시연은 별도 제출 묶음에 있다.

## 2. 실험 환경과 명령

**개발 환경**은 Linux 또는 WSL의 C11 컴파일러, GNU Make, libcurl 개발 헤더, curl, CA 인증서와 기본 도구(awk, cmp, sha256sum)다. cJSON은 저장소에 포함되어 있다. Debian·Ubuntu에서 필요한 도구가 없을 때만 다음과 같이 준비한다.

```sh
sudo apt-get update
sudo apt-get install -y build-essential libcurl4-openssl-dev curl ca-certificates coreutils diffutils mawk
```

압축을 푼 폴더 안에서 `make -s verify`를 실행한다. Windows에서 위 도구를 준비한 기본 WSL 배포판이 있다면 `VERIFY.cmd`를 더블클릭해 같은 명령을 호출할 수 있다. `START.html`은 사례를 보는 별도 시연 화면이다.

| 명령 | 실행 내용 | 새로 생성되는 파일 또는 확인 기준 |
| --- | --- | --- |
| `make -s verify` | 기상청 원문 확인부터 5개 실험 결과 파일 대조까지 | `reproduced/online/`에 입력·결과·PASS 생성 |
| `make -s raw` | HTML 원문 검사와 강수량 재추출만 수행 | `reproduced/raw/`에 기록 316개와 입력 2종 생성 |
| `make -s offline` | 동봉한 관측소별 강수 기록에서 동일 실험 재계산 | `reproduced/offline/`에 별도 저장 |
| `make -s check-repro` | 기존 입력·결과 없이 재생성하고 변조·누락 4종 검사 | [검사 기록](results/repro_checks.txt) |
| `make -s test` | 동봉한 입력으로 C 단위 검사와 재생 | 34,468개 검사, results 갱신 |
| `make -s audit` | 이력, 합성 입력, 충돌 반례와 발표 수치 점검 | 35개 순서 변화, 불일치 580건 |
| `make -s demo` | 브라우저와 모의 연동 시험 | 5절 추가 환경 필요 |

**결과 확인**은 `reproduced/online/results/compare.csv`에서 시작한다. `runs.json`에는 판단 근거, `orders.csv`에는 고정 순서 24개, `observations.csv`에는 기억 초기화 대조, `synthetic.csv`에는 합성 입력 교차표가 담긴다. 프로그램은 이 다섯 파일을 새로 만든 뒤 [기준 해시](Verification/outputs.sha256)와 대조한다. [직접 실행 예시](results/reproduce.txt)를 참고한다.

**연결이 끊기면** 같은 명령을 다시 실행한다. 원문은 컴퓨터의 `.kma-cache/`에만 저장하고 검증을 통과한 파일을 재사용한다. 원문이 변경되면 검사를 멈춘다. 오프라인 재현은 직접 선택해야 한다. [실패 원인별 조치](docs/VALIDATION.md)를 참고한다.

[Verification/study.c](Verification/study.c)가 8월 22일 06:48, 23일 06:10·06:11·06:44·06:45를 순서대로 출력한다. 두 날짜의 결과와 고조위 경계, 상충 기록, 감시 시간도 검사하며 불일치 시 종료 코드 1을 반환한다.

## 3. 판단 방법

| 역할 | 구현과 확인 지점 |
|---|---|
| 관측 자료 읽기 | src/data.c가 조석표와 시각별 강수량을 결합한다. 같은 지점·시각의 값이 충돌하면 한 값을 임의로 채택하지 않는다. |
| 지점 선택과 기억 | src/engine.c의 plan과 src/policy.c의 choose가 직전 15분 안에 기준을 충족한 관측소를 우선한다. 동순위는 시흥, 송도, 신현동, 인천연수 순이다. |
| 추가 조회 | evaluate가 기준을 충족한 지점 수의 하한과 상한을 갱신한다. 하한이 2 미만이고 상한이 2 이상이며 미조회 지점이 있을 때만 needs_more가 추가 조회를 요청한다. |
| 최종 권고 | src/policy.c의 enforce와 interval이 우선순위와 재조회 간격을 적용한다. |
| 담당자 확인 | src/record.c가 이전 확인 결과를 보관한다. 연동 시 다음 요청에 이를 포함한다. 주어진 시각 이후의 기록은 참조하지 않는다. |

국립해양조사원 인천 고조정보의 관심·주의·경계·위험 시작점은 각각 886·906·953·1,000 cm다. 아래는 이를 참고한 **실험 규칙**이다. 예측 고조위는 통로의 침수 깊이와 구분한다. 강수량은 각 시각 직전 60분의 누적값이다.

1. 예측 고조위가 누락되거나 조회한 동일 지점·시각의 관측값이 충돌하면 재확인한다.
2. 예상 만조까지의 시간 차가 60분을 넘으면 집중 감시에서 제외한다.
3. 953 cm 이상이면 강수량에 관계없이 우선점검을 권한다. 906 cm 이상 953 cm 미만이면 네 곳 중 두 곳 이상에서 각각 0.5 mm 이상일 때 우선점검을 권한다.
4. 앞 조건에 들지 않고 결측·불확실성이 있거나 1 cm 상승 시 점검 조건에 도달하거나 주의 기준 아래에서 두 곳 이상이 강수 기준에 이르면 재확인을 권한다.
5. 나머지는 기본적으로 관찰을 유지한다. 연동 시 LLM 제안에 따라 재확인할 수 있다. 제안만으로 우선점검을 지시할 수 없다.

우선점검 60초, 재확인 180초, 관찰 유지 600초, 집중 감시 제외 900초가 다음 조회까지의 권장 간격이다. 재생 실험에서는 저장된 시각을 그대로 순회한다. 강수 조건 확인을 위한 조회와 최종 점검 권고는 분리된다. 경계 단계도 현 구현에서는 강수 기록을 읽는다.

## 4. 결과와 검증 범위

| 2024년 · 한국 표준시 | 예측 고조위 | 관측소 조회 순서 | 권고 |
|---|---:|---|---|
| 8월 22일 06:48 | 967 cm | 시흥, 송도, 신현동 | 우선점검 · 60초 |
| 8월 23일 06:44 | 952 cm | 송도, 시흥, 신현동, 인천연수 | 재확인 · 180초 |
| 8월 23일 06:45 | 952 cm | 송도, 시흥 | 우선점검 · 60초 |

76개 시점에서 전수 조회와 권고가 모두 일치했다. 304회에서 246회로 줄어든 58회는 지점별 값을 읽은 횟수다. 네트워크 지연, API 비용, 현장 피해 감소를 측정하지 않았다. 합성 입력 12,960건에서는 580건의 차이가 나타났다. 실험 결과만으로 실제 침수 탐지율을 산출할 수 없다.

자료의 관측소 순서는 A 시흥(565), B 송도(631), C 신현동(367), D 인천연수(512)다. 내부 강수량은 0.1 mm 단위이며 −1은 결측, −2는 충돌, −3은 미조회다. 원자료 출처는 [data/origins.csv](data/origins.csv), [data/minute.csv](data/minute.csv), [data/forecast.csv](data/forecast.csv), [data/photos.csv](data/photos.csv)에 있다. 현장 사진은 시간 대조용이다.

## 5. 선택 사항

**브라우저와 모의 연동 재시험**에는 Linux, Node.js, Playwright, Chromium이 필요하다. 검증 후 아래 명령으로 오프라인 화면을 다시 만들고 두 브라우저 시험을 실행한다. 다른 서비스가 8765번 포트를 점유하지 않아야 한다.

```sh
npm install --no-save playwright
npx playwright install chromium
make -s demo
```

이미 설치된 Chromium을 쓰려면 CHROME_BIN 환경변수에 실행 파일 경로를 설정한다. [tests/live_mock.c](tests/live_mock.c)와 [tests/live_mock.mjs](tests/live_mock.mjs)는 인터넷 통신을 모의 함수로 바꾸어 LLM 응답 처리와 담당자 피드백, 통신 실패를 검사한다. results/live_mock.txt에 시험 결과가 있다.

**새 관측자료 연동**은 선택 사항이다. KMA_AUTH_KEY, KHOA_SERVICE_KEY, OPENAI_API_KEY를 실행 환경에만 설정한 뒤 `bin/sorae --serve`를 실행하고 http://127.0.0.1:8765/ 에서 LIVE RUN을 선택한다. 외부 서비스가 호출되며 사용료가 발생할 수 있다. OPENAI_MODEL 기본 구성은 gpt-4.1-mini다. 76개 시점의 실험과 모의 시험에서는 실제 LLM을 호출하지 않았다. 실제 연동은 기관별 권한과 응답 형식을 별도로 확인해야 한다. 주민 경보 발령과 시설 제어는 지원하지 않는다.

**Windows**에서는 오프라인 START.html을 바로 쓸 수 있다. 실행 파일을 별도로 만들려면 Zig와 GNU Make로 `make windows`를 실행해 bin/Sorae.exe를 생성한 후 REPLAY.cmd 또는 LIVE_RUN.cmd를 사용한다. 제출판 빌드와 모의 연동은 Linux에서 확인했다.

**WebAssembly 재빌드**는 Zig가 있는 환경에서 `make wasm`을 실행한 다음 `make start`를 실행한다. 기본 시연에는 이미 컴파일한 web/policy.wasm이 포함된다.
