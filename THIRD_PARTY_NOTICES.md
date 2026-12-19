# Third-party notices

Imagoryta 자체는 MIT 라이선스다 ([LICENSE](LICENSE)). 아래는 배포물에 포함되거나 빌드에 쓰이는 서드파티 구성 요소다.

## 라이브러리에 포함 (정적으로 컴파일됨)

### stb_image v2.34 · stb_image_write v1.19

- 출처: https://github.com/nothings/stb (커밋 `21866938dc8288aec83f31bb02e655a0d3847cd7`)
- 위치: `third_party/stb/` (원본 그대로, 수정 없음)
- 라이선스: Public Domain (Unlicense) 또는 MIT 중 택일 — `third_party/stb/LICENSE`, 패키지 `licenses/stb-LICENSE.txt`
- 용도: PNG · JPEG · BMP 픽셀 디코딩 (`stb_image`), JPEG 인코딩과 zlib deflate (`stb_image_write`).
  헤더 · 크기 검증, PNG/BMP 컨테이너 쓰기는 Imagoryta 자체 코드다.
- 심볼: `STB_IMAGE_STATIC` · `STB_IMAGE_WRITE_STATIC` 으로 한 번역 단위 (`src/codecs/StbBackend.cpp`) 안에만 정의되어 밖으로 내보내지 않는다.
  stb 헤더는 패키지에 들어가지 않는다.
- 특허: PNG · BMP · baseline/progressive JPEG 는 알려진 유효 특허 부담이 없는 형식으로 판단했다 (법률 검토가 아니다).

## 필수 의존성 (패키지에 포함하지 않음)

### Axiontela 0.3.0 (Base · IO)

- 같은 저장소 계열의 기반 SDK. 라이선스: MIT.
- `axiontela.lock.json` 이 고정 버전 · 다운로드 URL · SHA-256 을 지정한다. 정적 라이브러리로 링크된다.

## 시험 전용 (배포물에 포함하지 않음)

### doctest 2.5.0

- 출처: https://github.com/doctest/doctest (Axiontela 저장소의 `tests/third_party` 복사본)
- 라이선스: MIT — `tests/third_party/doctest/LICENSE.txt`
