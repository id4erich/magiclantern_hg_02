# eosm_af — EOS M 녹화용 AF / 수동 초점 모듈 설계

> 구현 후 변경: 모듈 파일 이름은 `af_eosm`(디렉터리 `modules/af_eosm`)이다. 모듈은 이름순으로 키를 받는데, crop_rec가 녹화 중 x5에서 지정되지 않은 방향키를 막기 때문에 crop_rec보다 먼저 키를 받아야 한다. 이 모듈이 쓰는 키는 crop_rec Customize buttons 설정보다 우선한다.

- 작성일: 2026-10-30
- 대상: Canon EOS M (EOSM.202), Danne 저장소 `dannephoto/magiclantern_hg_02` (커밋 `7a401f7`)
- 상태: 사용자 검토 대기

## 1. 목적

RAW 동영상 촬영(crop_rec + mlv_lite)에서 초점을 빠르고 확실하게 잡는다.

- AF를 쓸 수 있는 상황에서는 반셔터 한 번으로 Canon의 한 번 맞추는 AF(one-shot)를 쓴다.
- AF가 성능 때문에 동작하지 않거나 신뢰할 수 없는 상황에서는, 방향키로 ML이 렌즈 모터를 한 단계씩 움직이는 수동 초점으로 자연스럽게 넘어간다.

성공 기준:

1. crop_rec 프리셋(x5 프리뷰)에서 녹화 전 반셔터 한 번으로 AF가 맞는다(노트북에 나온 "돋보기 두 번 탭" 요령을 버튼 한 번으로 대신).
2. 녹화 중에도 방향키로 렌즈 초점을 움직일 수 있고, 이것이 RAW 녹화를 끊지 않는다.
3. AF가 실패하면 화면에 수동 초점 안내가 뜬다.
4. 렌즈가 MF이거나 무비 서보 AF가 켜져 있으면, 동작하지 않는 이유를 메뉴 경고로 알려 준다.

## 2. 근거 (사용자 노트북과 코드)

- RAW 녹화 중 연속 AF는 헌팅과 프레임 손실 때문에 쓸 수 없다. 녹화 전에 초점을 잡아야 한다(노트북 출처 [2][7]).
- x5 crop 모드에서는 돋보기를 두 번 탭해 잠깐 x1 화면으로 나가 2~3초 안에 사진처럼 AF하는 요령이 쓰인다(노트북 [3][4]).
- 권장 Canon 설정은 AF 방식 FlexiZone-Single, 무비 서보 AF OFF다(노트북 [10]~[12], `crop_rec.c` 6090행 부근 주석).
- Danne `crop_rec`는 DIGIC 5 기종에서 **모든 프리셋을 x5 프리뷰로** 돌린다. 녹화 중이 아니면서 x1이 되면 주기 작업(polling)이 다시 x5로 되돌린다(`crop_rec.c` 6062행 부근). 2~3초 창이 생기는 이유가 이것이다.
- 코어 `set_lv_zoom()`은 녹화 중에는 아무것도 하지 않는다(`src/shoot.c:727`).
- ML이 렌즈를 움직이는 `lens_focus()`는 렌즈가 MF이거나 연속/서보 AF가 켜져 있으면 동작하지 않는다(`src/lens.c`).

## 3. 동작 규칙

모듈 판단은 다음 입력만으로 결정한다: 녹화 중 여부, 프리뷰 배율(`lv_dispsize`), 렌즈 MF 여부, 연속/서보 AF 여부, 동영상 모드 여부.

| 상황 | 반셔터 | 설정한 방향키 |
|---|---|---|
| 렌즈 MF 또는 서보 AF ON | 개입 안 함(Canon 기본 동작) | 개입 안 함, 메뉴 경고 |
| 녹화 전, 프리뷰 x1 | 개입 안 함(Canon AF가 그대로 동작) | 렌즈 한 단계 구동 |
| 녹화 전, 프리뷰 x5 (crop_rec 프리셋) | **x1 전환 → AF → 확인 또는 시간 초과 → 반셔터 해제**. x5 복귀는 crop_rec가 처리 | 렌즈 한 단계 구동 |
| 녹화 중, 프리뷰 x1 | 개입 안 함(Canon one-shot AF) | 렌즈 한 단계 구동 |
| 녹화 중, 프리뷰 x5 | 이벤트를 막고 "Manual focus: ◀▶" 안내 (AF 헌팅·프레임 손실 방지) | 렌즈 한 단계 구동 |
| x5 AF 실패 (시간 안에 초점 확인 신호 없음) | "AF failed - use ◀▶" 안내 | 렌즈 한 단계 구동 |

- 수동 구동은 렌즈 MF 스위치가 아니라, AF 모드를 유지한 채 ML이 렌즈 모터를 움직이는 방식이다. EF-M·STM 같은 전자식 렌즈가 필요하다.
- 방향키는 사진 모드나 ML 메뉴가 열려 있을 때는 건드리지 않는다(동영상 모드, 라이브뷰, 메뉴 닫힘일 때만).

## 4. 구성

### 4.1 파일

- `modules/eosm_af/eosm_af.c` — 키 처리, AF 작업, 메뉴(약 200줄 예상)
- `modules/eosm_af/eosm_af_decide.c/.h` — 판단 함수(ML 헤더 없이 PC에서도 컴파일)
- `docker/Dockerfile`, `docker/build-eosm.sh` — 빌드 환경(이 저장소는 python2, make 4.2 이하, gcc 10 미만이 필요해 Docker `ubuntu:20.04`에서 빌드)
- `modules/eosm_af/Makefile` — 기존 모듈 Makefile 형식 그대로
- `modules/eosm_af/README.rst` — 모듈 설명(모듈 문자열 생성에 필요)
- `modules/Makefile.modules.default` — `ML_MODULES` 목록에 `eosm_af` 추가

`crop_rec.c`와 코어 소스는 수정하지 않는다. 앞서 만든 포커스 수정 패치(`eosm-focus-af-notify.danne.patch`)를 먼저 적용하는 것을 권장한다. 모듈은 이 패치 없이도 동작하지만, 패치가 있어야 휠/키 단계가 방향을 가지고 정확히 상쇄되고, 실패가 화면에 안내된다.

### 4.2 내부 구성 단위

1. **판단 함수** `eosm_af_decide(...)` — 3절 표를 그대로 옮긴 순수 함수. 입력은 위 다섯 가지 상태, 출력은 `PASS`(개입 안 함), `AF_X1`(x1 전환 후 AF), `BLOCK_MANUAL`(막고 수동 안내) 중 하나. 카메라 상태를 직접 읽지 않으므로 PC에서 따로 검사할 수 있다.
2. **키 처리** (`CBR_KEYPRESS`)
   - 반셔터 누름: 판단 결과가 `AF_X1`이면 이벤트를 막고(0 반환) AF 작업을 별도 task로 띄운다. `BLOCK_MANUAL`이면 막고 안내한다. `PASS`면 그대로 통과시킨다.
   - 설정한 방향키 누름: 모듈 사용 중이고 렌즈 구동이 가능하면 `lens_focus_enqueue_step(±1)`을 부르고 이벤트를 막는다.
3. **AF 작업** (`run_in_separate_task`)
   - `set_lv_zoom(1)` → `SW1(1, 0)` → 최대 `AF 대기 시간` 동안 `get_focus_confirmation()`을 20ms 간격으로 확인 → `SW1(0, 0)`.
   - 확인되지 않으면 실패 안내를 띄운다.
   - 작업이 끝났는데 crop_rec가 x5로 되돌리지 않았으면(crop_rec 미사용) 원래 배율로 `set_lv_zoom()`.
   - 같은 작업이 겹쳐 실행되지 않도록 실행 중 플래그를 둔다.
4. **메뉴** (Focus 메뉴 아래 "EOS M AF")
   - `EOS M AF`: OFF / ON
   - `Manual focus keys`: OFF / ◀▶ / ▲▼ (기본 ◀▶)
   - `AF in crop (x1 switch)`: OFF / ON (기본 ON)
   - `AF timeout`: 0.5~3.0초 (기본 1.5초)
   - 경고: 렌즈 MF → "Set lens/camera to AF for ML focus drive", 서보 AF ON → "Disable Movie Servo AF".
   - 도움말: "crop_rec의 Customize buttons에서 같은 방향키와 Half-Shutter를 OFF로 두세요."
   - 도움말: "mlv_lite의 Rec trigger를 Half-shutter로 쓰면, 녹화 중 x5에서 반셔터를 이 모듈이 막으므로 함께 쓰지 마세요." (모듈 키 처리는 이름순으로 불려 `eosm_af`가 `mlv_lite`보다 먼저 이벤트를 받는다)

### 4.3 사용하는 코어/모듈 함수

| 함수 | 위치 | 용도 |
|---|---|---|
| `lens_focus_enqueue_step(int)` | `src/focus.c` | 렌즈 한 단계 구동(Step Size·Wait 설정 재사용) |
| `get_focus_confirmation()` | `src/focus.c` | AF 초점 확인(EOS M 주소 `0x420F0`) |
| `is_manual_focus()`, `is_continuous_af()` | `src/focus.c` | 동작 가능 여부 |
| `set_lv_zoom(int)` | `src/shoot.c` | x1 전환(녹화 중에는 코어가 자체 거부) |
| `SW1(int, int)` | `src/lens.c` | 반셔터 누름/해제 |
| `crop_rec_is_enabled()` | `modules/crop_rec` | 약한 참조. 없으면 0으로 간주 |

## 5. 오류 처리

- AF 작업 중 사용자가 녹화를 시작하면: `SW1(0,0)`으로 반셔터를 즉시 해제하고 종료한다.
- 렌즈 구동 실패(소프트 리밋, 확인 없음): 코어가 안내를 띄운다. 모듈은 추가로 아무것도 하지 않는다.
- crop_rec가 없는 빌드: 약한 참조로 연결해서 로드 실패가 없도록 한다.
- 키 충돌: crop_rec는 이름순으로 먼저 키를 받으므로, crop_rec가 같은 방향키를 쓰도록 설정돼 있으면 이 모듈은 그 키를 받지 못한다. 동작 오류가 아니라 설정 문제이므로 메뉴 도움말로 안내한다(4.2절).

## 6. 검증

### PC에서 (자동)

- 판단 함수 자체 검사: 3절 표의 각 행을 입력으로 넣고 기대 출력과 비교하는 작은 C 프로그램(`modules/eosm_af/test_decide.c`). 호스트 `gcc`로 WSL에서 실행한다.
- Danne 저장소 전체를 WSL에서 EOS M으로 빌드하고 `eosm_af.mo`가 생성되는지 확인한다.

### 카메라에서 (사용자, 이 순서로)

1. **가장 먼저:** mlv_lite RAW 녹화 중 방향키로 렌즈를 움직였을 때 프레임 손실이나 녹화 중단이 없는지 확인한다. 문제가 있으면 녹화 중 구동을 끄는 방향으로 설계를 바꾼다.
2. crop 프리셋에서 녹화 전 반셔터 → x1 전환 → AF → x5 복귀와 프리뷰가 정상인지 확인한다.
3. AF가 맞을 때 `FOCUS_CONFIRMATION`이 실제로 켜지는지 확인한다(안 켜지면 항상 "AF failed"가 뜨므로 바로 드러난다).

## 7. 범위 밖

- 녹화 중 연속 AF(노트북 근거상 불가능)
- 터치 AF 위치 지정, 얼굴 추적
- crop_rec 프리뷰 레지스터를 고쳐 x5에서 AF가 정확하게 동작하도록 만드는 일(실기 역공학 필요)
- magiclantern_simplified 저장소 지원(Danne 기반으로 결정)
