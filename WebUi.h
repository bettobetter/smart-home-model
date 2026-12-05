#pragma once

const char WEB_UI[] PROGMEM = R"HTML(
<!doctype html>
<html lang="vi">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Nhà thông minh S3</title>

<style>
* {
  box-sizing: border-box;
}

body {
  margin: 0;
  padding: 28px;
  background: #edf3f8;
  color: #193047;
  font-family: Arial, sans-serif;
}

.container {
  max-width: 1100px;
  margin: auto;
}

h1 {
  margin: 0 0 12px;
  font-size: 32px;
}

.subtitle {
  color: #607588;
  line-height: 1.6;
}

h2 {
  margin: 0 0 24px;
  font-size: 23px;
}

p {
  line-height: 1.6;
}

.grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 20px;
  align-items: start;
}

section {
  min-width: 0;
  padding: 26px;
  background: #ffffff;
  border-radius: 20px;
  box-shadow: 0 8px 28px rgba(25, 48, 71, 0.05);
}

.value {
  font-size: 28px;
  font-weight: 700;
  overflow-wrap: anywhere;
}

.buttons {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin: 18px 0;
}

button {
  padding: 12px 15px;
  border: none;
  border-radius: 10px;
  background: #14779a;
  color: white;
  font-size: 14px;
  cursor: pointer;
}

button:hover {
  background: #105f7c;
}

button:disabled {
  opacity: 0.45;
  cursor: default;
}

button:focus-visible,
summary:focus-visible {
  outline: 3px solid #72b7d4;
  outline-offset: 3px;
}

small,
.hint {
  color: #62788a;
  font-size: 14px;
  line-height: 1.7;
}

#notice,
#error {
  padding: 15px 18px;
  border-radius: 12px;
  margin: 20px 0;
  line-height: 1.6;
}

#notice {
  background: #fff1cc;
}

#error {
  background: #ffe6e3;
  color: #983529;
}

#error:empty {
  display: none;
}

.sensor-badge {
  padding: 15px;
  border-radius: 12px;
  background: #e6eef4;
  font-weight: 700;
}

.sensor-badge.day {
  background: #fff0b8;
  color: #745500;
}

.sensor-badge.night {
  background: #263e60;
  color: #ffffff;
}

progress {
  display: block;
  width: 100%;
  height: 14px;
  margin: 12px 0 18px;
  accent-color: #14779a;
}

details {
  margin-top: 18px;
  font-size: 14px;
  line-height: 1.7;
}

summary {
  cursor: pointer;
  color: #14779a;
}

ol {
  padding-left: 22px;
}

.temperature-card {
  background: linear-gradient(145deg, #ffffff, #e7f5fb);
}

.temperature-label {
  margin: 0;
  color: #607f90;
  font-size: 15px;
}

.temperature-reading {
  display: flex;
  align-items: baseline;
  gap: 7px;
  padding: 24px 0 12px;
}

.temperature-value {
  color: #126d91;
  font-size: clamp(48px, 5vw, 68px);
  font-weight: 700;
  line-height: 1.1;
  letter-spacing: -2px;
  font-variant-numeric: tabular-nums;
}

.temperature-unit {
  color: #51889f;
  font-size: 28px;
}

.temperature-status {
  min-height: 24px;
  margin: 10px 0 26px;
  color: #607f90;
  font-size: 14px;
}

.temperature-footer {
  display: flex;
  flex-wrap: wrap;
  justify-content: space-between;
  gap: 8px;
  padding-top: 17px;
  border-top: 1px solid #cee3ed;
  color: #607f90;
  font-size: 12px;
}

.mode {
  color: #476579;
  font-size: 14px;
}

.camera-card {
  margin-top: 20px;
}

.camera-card img {
  display: block;
  max-width: 100%;
  height: auto;
  margin-top: 18px;
  border-radius: 14px;
}

.camera-card img[hidden] {
  display: none;
}

#streamUrl {
  overflow-wrap: anywhere;
  color: #14779a;
}

@media (max-width: 900px) {
  .grid {
    grid-template-columns: repeat(2, minmax(0, 1fr));
  }
}

@media (max-width: 600px) {
  body {
    padding: 16px;
  }

  h1 {
    font-size: 26px;
  }

  .grid {
    grid-template-columns: 1fr;
  }

  section {
    padding: 22px;
  }
}
</style>
</head>

<body>
<main class="container">
  <h1>Nhà thông minh ESP32-S3</h1>
  <p class="subtitle">Giám sát và điều khiển trong mạng nội bộ</p>

  <div id="notice" role="status">Đang kết nối…</div>
  <div id="error" role="alert"></div>

  <div class="grid">

    <section>
      <h2>Đèn & ánh sáng</h2>

      <div id="lightReading" class="value">—</div>
      <p id="lightState">Đang chờ dữ liệu</p>

      <p><strong>Tín hiệu mới nhất từ module</strong></p>
      <div id="ldrInstant" class="sensor-badge">
        Chưa có dữ liệu
      </div>

      <p id="ldrMapping" class="hint"></p>

      <label id="lightCountdown" for="lightProgress">
        Đang chờ tín hiệu
      </label>
      <progress id="lightProgress" max="5000" value="0"></progress>

      <div class="buttons">
        <button data-device="light" data-value="on" disabled>
          Bật đèn
        </button>
        <button data-device="light" data-value="off" disabled>
          Tắt đèn
        </button>
        <button data-device="light" data-value="auto" disabled>
          Về tự động
        </button>
      </div>

      <p id="lightMode" class="mode"></p>

      <small>
        Lệnh thủ công được giữ đến khi trời đổi trạng thái.
        Thanh trên biểu thị thời gian xác nhận, không phải độ sáng.
      </small>

      <details>
        <summary>Cách căn ngưỡng sáng/tối</summary>
        <ol>
          <li>
            Che quang trở: ô tín hiệu phải báo TỐI.
            Chiếu sáng: phải chuyển sang SÁNG.
          </li>
          <li>
            Nếu hiển thị ngược, đảo LDR_DARK_IS_HIGH
            trong Config.h rồi nạp lại.
          </li>
          <li>
            Đặt cảm biến ở mức ánh sáng muốn chuyển đèn,
            vặn biến trở chậm tới điểm tín hiệu vừa đổi.
          </li>
          <li>
            Giữ ổn định 5 giây để xác nhận.
            Chọn Về tự động nếu đang ưu tiên thủ công.
          </li>
        </ol>
        <p>
          Module ba chân chỉ gửi DO = 0 hoặc 1,
          không cung cấp số đo lux.
        </p>
      </details>
    </section>

    <section class="temperature-card">
      <h2>Nhiệt độ</h2>
      <p class="temperature-label">Nhiệt độ trong phòng</p>

      <div class="temperature-reading">
        <span id="temp" class="temperature-value"
              aria-live="polite">—</span>
        <span class="temperature-unit">°C</span>
      </div>

      <p id="tempStatus" class="temperature-status">
        Đang chờ dữ liệu cảm biến
      </p>

      <div class="temperature-footer">
        <span>DS18B20</span>
        <span>Cập nhật khoảng 2 giây</span>
      </div>
    </section>

    <section>
      <h2>Cửa mô hình</h2>
      <div id="distance" class="value">—</div>
      <p id="doorState">Đang chờ dữ liệu</p>

      <div class="buttons">
        <button data-device="door" data-value="open" disabled>
          Mở cửa
        </button>
        <button data-device="door" data-value="auto" disabled>
          Về tự động
        </button>
      </div>

      <small>
        Khoảng cách ≤5 cm: mở và giữ mở.
        Không có vật trong vùng 5 cm liên tục khoảng 1 giây:
        đóng cửa. Mở thủ công giữ đến khi chọn tự động.
        Chỉ dùng cho cửa nhẹ trong mô hình.
      </small>
    </section>

    <section>
      <h2>Khí gas / khói</h2>
      <div id="gas" class="value">—</div>
      <p id="gasState">Đang chờ dữ liệu</p>

      <small>
        Giá trị ADC thô, không phải ppm.
        Không thay thế thiết bị báo gas chuyên dụng.
      </small>
    </section>

  </div>

  <section class="camera-card">
    <h2>Camera</h2>
    <p id="cameraState">Đang kiểm tra camera…</p>

    <div class="buttons">
      <button id="snap" disabled>Chụp ảnh mới</button>
    </div>

    <p id="streamUrl"></p>

    <small>
      Nút trên lấy ảnh tĩnh.
      Dùng chương trình Python để xem và lưu video.
      Không mở nhiều chương trình nhận camera cùng lúc.
    </small>

    <p id="photoStatus" class="hint" role="status"></p>
    <img id="photo" alt="Ảnh từ camera OV3660" hidden>
  </section>
</main>

<script>
const el = id => document.getElementById(id);
const controlButtons = document.querySelectorAll('[data-device]');

let busy = false;
let polling = false;
let hardwareReady = false;
let previousTemperature = null;

function isNumber(value) {
  return typeof value === 'number' && Number.isFinite(value);
}

function lockControls() {
  controlButtons.forEach(button => {
    button.disabled = !hardwareReady || busy;
  });
}

function updateTemperature(value) {
  if (!isNumber(value)) {
    el('temp').textContent = '—';
    el('tempStatus').textContent = 'Chưa có dữ liệu cảm biến';
    previousTemperature = null;
    return;
  }

  const displayed = value.toFixed(1);

  if (displayed !== previousTemperature) {
    el('temp').textContent = displayed;
    previousTemperature = displayed;
  }

  el('tempStatus').textContent = 'Đang nhận dữ liệu cảm biến';
}

async function refresh() {
  if (polling) return;
  polling = true;

  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), 5000);

  try {
    const response = await fetch('/api/status', {
      cache: 'no-store',
      signal: controller.signal
    });

    if (!response.ok) {
      throw new Error('HTTP ' + response.status);
    }

    const s = await response.json();
    hardwareReady = Boolean(s.hardware);

    el('notice').textContent = hardwareReady
      ? 'Phần cứng đã bật • ' + s.ip
      : 'Chưa kích hoạt phần cứng — kiểm tra Config.h';

    const hasLdr = s.ldrRaw === 0 || s.ldrRaw === 1;
    const sky = s.sky || 'Chưa xác định';
    const darkLevel = s.ldrDarkLevel === 0 ? 0 : 1;
    const dark = hasLdr && s.ldrRaw === darkLevel;

    el('lightReading').textContent = hasLdr
      ? sky + ' (đã xác nhận)'
      : 'Chưa có dữ liệu';

    el('lightState').textContent =
      'Đèn ' + (s.light ? 'BẬT' : 'TẮT') + ' • Trời: ' + sky;

    el('ldrInstant').textContent = hasLdr
      ? (dark ? 'TỐI' : 'SÁNG') + ' • DO=' + s.ldrRaw
      : 'Chưa có dữ liệu';

    el('ldrInstant').className =
      'sensor-badge' + (hasLdr ? (dark ? ' night' : ' day') : '');

    el('ldrMapping').textContent = hasLdr
      ? 'GPIO' + (s.ldrPin ?? '?') +
        ' • DO=' + darkLevel + ' là tối, DO=' +
        (1 - darkLevel) + ' là sáng.'
      : '';

    const duration = isNumber(s.lightConfirmMs) && s.lightConfirmMs > 0
      ? s.lightConfirmMs : 5000;

    const remaining = isNumber(s.lightRemainingMs)
      ? Math.max(0, Math.min(duration, s.lightRemainingMs)) : duration;

    el('lightProgress').max = duration;
    el('lightProgress').value = !hasLdr
      ? 0
      : s.lightConfirming ? duration - remaining : duration;

    el('lightCountdown').textContent = !hasLdr
      ? 'Đang chờ tín hiệu'
      : s.lightConfirming
        ? 'Đang xác nhận ' +
          (s.lightPendingDark ? 'TỐI' : 'SÁNG') +
          ' — còn ' + (remaining / 1000).toFixed(1) + ' giây'
        : 'Đã ổn định: ' + sky;

    el('lightMode').textContent = s.lightManual
      ? 'Ưu tiên thủ công — chờ trời đổi trạng thái'
      : 'Tự động';

    updateTemperature(s.temp);

    el('distance').textContent = isNumber(s.distance)
      ? s.distance.toFixed(1) + ' cm'
      : 'Chưa có dữ liệu';

    el('doorState').textContent =
      (s.door ? 'Cửa đang mở' : 'Cửa đang đóng') +
      (s.doorManual ? ' • Giữ mở thủ công' : ' • Tự động');

    el('gas').textContent = isNumber(s.gasRaw)
      ? s.gasRaw + ' ADC'
      : 'Chưa có dữ liệu';

    el('gasState').textContent = s.gasState || 'Chưa có dữ liệu';

    el('cameraState').textContent = s.camera
      ? 'Camera sẵn sàng'
      : 'Camera chưa bật hoặc khởi tạo thất bại';

    el('snap').disabled = !s.camera;

    el('streamUrl').textContent = s.stream
      ? 'Địa chỉ luồng MJPEG: http://' + s.ip + ':81/stream'
      : '';

    el('error').textContent = '';
    lockControls();

  } catch (error) {
    hardwareReady = false;
    lockControls();
    el('snap').disabled = true;
    el('tempStatus').textContent =
      'Mất kết nối — số đo hiển thị có thể đã cũ';
    el('error').textContent =
      'Không cập nhật được dữ liệu. Kiểm tra Wi-Fi và nguồn ESP32. ' +
      (error.name === 'AbortError' ? 'Hết thời gian chờ.' : error.message);
  } finally {
    clearTimeout(timer);
    polling = false;
  }
}

controlButtons.forEach(button => {
  button.addEventListener('click', async () => {
    if (busy || !hardwareReady) return;

    busy = true;
    lockControls();

    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 5000);

    try {
      const response = await fetch('/api/control', {
        method: 'POST',
        headers: {
          'Content-Type': 'application/x-www-form-urlencoded'
        },
        body: new URLSearchParams({
          device: button.dataset.device,
          value: button.dataset.value
        }),
        signal: controller.signal
      });

      if (!response.ok) {
        throw new Error(await response.text());
      }

    } catch (error) {
      alert('Chưa xác nhận được lệnh: ' +
        (error.name === 'AbortError'
          ? 'Hết thời gian chờ.'
          : error.message));
    } finally {
      clearTimeout(timer);
      busy = false;
      lockControls();
      await refresh();
    }
  });
});

el('snap').addEventListener('click', () => {
  el('photoStatus').textContent = 'Đang lấy ảnh…';
  el('photo').hidden = false;
  el('photo').src = '/capture?t=' + Date.now();
});

el('photo').addEventListener('load', () => {
  el('photoStatus').textContent = 'Ảnh chụp mới nhất';
});

el('photo').addEventListener('error', () => {
  el('photo').hidden = true;
  el('photoStatus').textContent =
    'Chưa lấy được ảnh. Camera có thể đang bận.';
});

refresh();
setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";