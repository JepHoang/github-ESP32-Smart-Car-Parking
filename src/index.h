#ifndef INDEX_H
#define INDEX_H

#include <pgmspace.h>

const char DASHBOARD_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>HỆ THỐNG GIÁM SÁT BÃI ĐỖ XE THÔNG MINH</title>
  <style>
    :root {
      --bg-color: #f7f7f7;
      --text-main: #111;
      --text-muted: #888;
      --border-color: #ddd;
      --green: #16a34a;
      --red: #ef4444;
      --orange: #d97706;
      --gray: #6b7280;
      --bg-free: #f0fdf4;
      --bg-occ: #fef2f2;
    }

    *, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }

    body {
      font-family: 'Courier New', Courier, monospace;
      background: var(--bg-color);
      color: var(--text-main);
      font-size: 14px; line-height: 1.6;
    }

    .wrap { max-width: 860px; margin: 0 auto; padding: 24px 16px 40px; }

    header {
      display: flex; align-items: baseline; justify-content: space-between; flex-wrap: wrap; gap: 8px;
      border-bottom: 2px solid var(--text-main); padding-bottom: 10px; margin-bottom: 20px;
    }

    .site-title { font-size: 18px; font-weight: bold; letter-spacing: 4px; text-transform: uppercase; }
    
    .conn-row { display: flex; flex-direction: column; align-items: flex-end; gap: 4px; font-size: 12px; color: #555; }
    .conn-status { display: flex; align-items: center; gap: 6px; }
    
    .dot { width: 9px; height: 9px; border-radius: 50%; background: #bbb; flex-shrink: 0; }
    .dot.ok  { background: #22c55e; }
    .dot.err { background: var(--red); }

    #alarm {
      display: none; background: var(--red); color: #fff; text-align: center;
      padding: 11px; font-weight: bold; font-size: 13px; letter-spacing: 3px; margin-bottom: 20px;
    }

    h2 {
      font-size: 10px; letter-spacing: 3px; text-transform: uppercase; color: var(--text-muted);
      border-bottom: 1px solid var(--border-color); padding-bottom: 5px; margin-bottom: 12px;
    }
    section { margin-bottom: 28px; }

    .kpi-row { display: grid; grid-template-columns: repeat(4, 1fr); gap: 8px; }
    @media (max-width: 500px) { .kpi-row { grid-template-columns: repeat(2, 1fr); } }

    .kpi, .gate-box { border: 1px solid var(--border-color); background: #fff; padding: 14px 8px; text-align: center; }
    .kpi-val { font-size: 30px; font-weight: bold; line-height: 1; margin-bottom: 4px; }
    .kpi-lbl, .gate-lbl { font-size: 10px; color: var(--text-muted); letter-spacing: 2px; text-transform: uppercase; }

    .green  { color: var(--green); }
    .red    { color: var(--red); }
    .orange { color: var(--orange); }
    .gray   { color: var(--gray); }

    .gate-row { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
    .gate-box { padding: 14px; }
    .gate-lbl { margin-bottom: 6px; }
    .gate-state { font-size: 13px; font-weight: bold; letter-spacing: 1px; }

    .s0 { color: #9ca3af; } .s1 { color: var(--orange); } .s2 { color: var(--green); }

    .slot-grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 6px; }
    @media (max-width: 400px) { .slot-grid { grid-template-columns: repeat(2, 1fr); } }

    .slot { border: 1px solid var(--border-color); background: #fff; padding: 16px 4px; text-align: center; transition: all 0.3s; }
    .slot.free { background: var(--bg-free); border-color: #86efac; color: #15803d; }
    .slot.occ  { background: var(--bg-occ); border-color: #fca5a5; color: #b91c1c; }
    .slot-num { display: block; font-size: 20px; font-weight: bold; line-height: 1; }

    .legend { display: flex; gap: 16px; margin-top: 8px; }
    .legend-item { display: flex; align-items: center; gap: 6px; font-size: 11px; color: #666; }
    .legend-sq { width: 12px; height: 12px; border: 1px solid; flex-shrink: 0; }
    .legend-sq.free { background: var(--bg-free); border-color: #86efac; }
    .legend-sq.occ  { background: var(--bg-occ); border-color: #fca5a5; }

    .sensor-row { display: flex; gap: 8px; flex-wrap: wrap; margin-bottom: 12px; }
    .sensor-badge { font-size: 12px; padding: 4px 10px; border: 1px solid var(--border-color); background: #fff; }
    .sensor-badge.ok     { border-color: #86efac; color: #15803d; background: var(--bg-free); }
    .sensor-badge.warn   { border-color: #fcd34d; color: #92400e; background: #fffbeb; }
    .sensor-badge.danger { border-color: #fca5a5; color: #b91c1c; background: var(--bg-occ); }

    .bar-wrap { margin-top: 4px; }
    .bar-meta { display: flex; justify-content: space-between; font-size: 11px; color: var(--text-muted); margin-bottom: 4px; }
    .bar-track { height: 7px; background: #e5e7eb; border: 1px solid var(--border-color); }
    .bar-fill { height: 100%; background: #22c55e; transition: width 0.5s, background 0.5s; }
    .bar-fill.warn   { background: #f59e0b; }
    .bar-fill.danger { background: var(--red); }

    .tbl-wrap { overflow-x: auto; }
    table { width: 100%; border-collapse: collapse; }
    thead tr { border-bottom: 2px solid var(--text-main); }
    th { text-align: left; padding: 6px 10px; font-size: 10px; letter-spacing: 2px; text-transform: uppercase; color: var(--text-muted); font-weight: normal; }
    td { padding: 7px 10px; border-bottom: 1px solid #eee; font-size: 13px; }
    tbody tr:last-child td { border-bottom: none; }
    .td-uid { font-weight: bold; letter-spacing: 1px; }
    .no-tx { text-align: center; padding: 24px; color: #aaa; font-size: 12px; letter-spacing: 2px; }

    .search-input { width: 100%; padding: 10px; margin-bottom: 15px; border: 1px solid #ccc; font-family: inherit; font-size: 13px; }
    .search-input:focus { outline: none; border-color: #888; }

    footer { border-top: 1px solid var(--border-color); padding-top: 10px; font-size: 11px; color: #bbb; letter-spacing: 2px; display: flex; justify-content: space-between; flex-wrap: wrap; gap: 4px; }
    .btn-update { font-weight: bold; color: var(--text-main); text-decoration: underline; cursor: pointer; }
  </style>
</head>
<body>

<div class="wrap">
  <header>
    <div class="site-title">HỆ THỐNG GIÁM SÁT BÃI ĐỖ XE THÔNG MINH</div>
    <div class="conn-row">
      <div class="conn-status">
        <div class="dot" id="cDot"></div>
        <span id="cTxt">Đang kết nối...</span>
      </div>
      <div style="color: #888;">IP: <span id="ipTxt">---</span></div>
    </div>
  </header>

  <div id="alarm">🔥 CẢNH BÁO CHÁY NỔ — THOÁT HIỂM NGAY — CẢ HAI CỔNG ĐÃ MỞ 🔥</div>

  <section>
    <h2>TRẠNG THÁI TỔNG QUAN</h2>
    <div class="kpi-row">
      <div class="kpi"><div class="kpi-val green" id="kFree">—</div><div class="kpi-lbl">VỊ TRÍ TRỐNG</div></div>
      <div class="kpi"><div class="kpi-val gray" id="kUsed">—</div><div class="kpi-lbl">VỊ TRÍ ĐANG SỬ DỤNG</div></div>
      <div class="kpi"><div class="kpi-val green" id="kSmoke" style="font-size:22px">—</div><div class="kpi-lbl">KHÓI & GAS</div></div>
      <div class="kpi"><div class="kpi-val green" id="kFlame" style="font-size:22px">—</div><div class="kpi-lbl">CẢNH BÁO CHÁY</div></div>
    </div>
  </section>

  <section>
    <h2>TRẠNG THÁI CỔNG RA/CỔNG VÀO</h2>
    <div class="gate-row">
      <div class="gate-box"><div class="gate-lbl">CỔNG VÀO</div><div class="gate-state s0" id="gIN">Đang chờ xe</div></div>
      <div class="gate-box"><div class="gate-lbl">CỔNG RA</div><div class="gate-state s0" id="gOUT">Đang chờ xe</div></div>
    </div>
  </section>

  <section>
    <h2>TRẠNG THÁI 8 VỊ TRÍ ĐỖ</h2>
    <div class="slot-grid" id="slotGrid"></div>
    <div class="legend">
      <div class="legend-item"><div class="legend-sq free"></div> Còn trống</div>
      <div class="legend-item"><div class="legend-sq occ"></div> Đã có xe</div>
    </div>
  </section>

  <section>
    <h2>CẢM BIẾN AN TOÀN</h2>
    <div class="sensor-row">
      <div class="sensor-badge ok" id="badgeFlame">Cảm biến lửa: An toàn</div>
      <div class="sensor-badge ok" id="badgeSmoke">Cảm biến khói: An toàn</div>
    </div>
    <div class="bar-wrap">
      <div class="bar-meta"><span>Nồng độ khói/gas</span><span id="barLbl">0 %</span></div>
      <div class="bar-track"><div class="bar-fill" id="barFill" style="width:0%"></div></div>
    </div>
  </section>

  <section>
    <h2>LỊCH SỬ PHƯƠNG TIỆN &nbsp;<span id="txCount" style="font-weight:normal;color:#bbb">(0)</span></h2>
    <input type="text" id="searchInput" onkeyup="searchTable()" class="search-input" placeholder="🔍 Nhập mã thẻ để tìm kiếm (VD: BE78)...">
    <div class="tbl-wrap">
      <table>
        <thead><tr><th>#</th><th>MÃ THẺ (UID)</th><th>THỜI LƯỢNG ĐỖ</th><th>PHÍ GỬI XE (VNĐ)</th></tr></thead>
        <tbody id="txBody"><tr><td colspan="4" class="no-tx">Chưa ghi nhận phương tiện</td></tr></tbody>
      </table>
    </div>
  </section>

  <footer>
    <span>Đồ án hệ thống bãi đỗ xe thông minh</span>
    <a href="/update" class="btn-update">CẬP NHẬT PHẦN MỀM (OTA)</a>
    <span>WebSocket / <span id="fIP">—</span></span>
  </footer>
</div>

<script>
  const getId = id => document.getElementById(id);

  const GATE_STATES = [
    { text: 'Đang chờ xe', colorClass: 's0' },
    { text: 'Mời quẹt thẻ', colorClass: 's1' },
    { text: 'Đang mở', colorClass: 's2' },
    { text: 'Đang đóng', colorClass: 's0' }
  ];

  const initSlotGrid = () => {
    let html = '';
    for (let i = 0; i < 8; i++) {
      html += `<div class="slot free" id="sl${i}"><span class="slot-num">${i + 1}</span></div>`;
    }
    getId('slotGrid').innerHTML = html;
  };
  initSlotGrid();

  const renderUI = (data) => {
    const usedSlots = data.t - data.f;
    const smokePercent = Math.min(100, Math.round(data.smoke / 40.95));
    const isSmokeDanger = (smokePercent > 50 || data.flame);
    const isSmokeWarn = (!isSmokeDanger && smokePercent >= 20);

    getId('kFree').textContent = data.f;
    getId('kFree').className = `kpi-val ${data.f === 0 ? 'red' : 'green'}`;
    getId('kUsed').textContent = usedSlots;

    getId('kSmoke').textContent = isSmokeDanger ? 'NGUY HIỂM' : (isSmokeWarn ? 'CẢNH BÁO' : 'AN TOÀN');
    getId('kSmoke').className = `kpi-val ${isSmokeDanger ? 'red' : (isSmokeWarn ? 'orange' : 'green')}`;
    
    getId('kFlame').textContent = data.flame ? 'NGUY HIỂM' : 'AN TOÀN';
    getId('kFlame').className = `kpi-val ${data.flame ? 'red' : 'green'}`;
    
    getId('alarm').style.display = data.fire ? 'block' : 'none';

    updateGateText('gIN', data.stIN);
    updateGateText('gOUT', data.stOUT);

    if (data.slots) {
      data.slots.forEach((isOcc, idx) => {
        getId(`sl${idx}`).className = `slot ${isOcc ? 'occ' : 'free'}`;
      });
    }

    getId('badgeFlame').textContent = `Cảm biến lửa: ${data.flame ? 'Phát hiện!' : 'An toàn'}`;
    getId('badgeFlame').className = `sensor-badge ${data.flame ? 'danger' : 'ok'}`;

    getId('badgeSmoke').textContent = `Cảm biến khói: ${isSmokeDanger ? 'Nguy hiểm' : (isSmokeWarn ? 'Cảnh báo' : 'An toàn')}`;
    getId('badgeSmoke').className = `sensor-badge ${isSmokeDanger ? 'danger' : (isSmokeWarn ? 'warn' : 'ok')}`;

    getId('barFill').style.width = `${smokePercent}%`;
    getId('barFill').className = `bar-fill ${isSmokeDanger ? 'danger' : (isSmokeWarn ? 'warn' : '')}`;
    getId('barLbl').textContent = `${smokePercent} %`;

    renderTable(data.tx);
  };

  const updateGateText = (elementId, stateIndex) => {
    const stateInfo = GATE_STATES[stateIndex] || GATE_STATES[0];
    const el = getId(elementId);
    el.textContent = stateInfo.text;
    el.className = `gate-state ${stateInfo.colorClass}`;
  };

  const searchTable = () => {
    const input = getId('searchInput').value.toUpperCase();
    const rows = getId('txBody').getElementsByTagName('tr');
    
    for (let row of rows) {
      const tdUid = row.getElementsByTagName('td')[1]; 
      if (tdUid && tdUid.className !== 'no-tx') {
        const textVal = tdUid.textContent || tdUid.innerText;
        row.style.display = textVal.toUpperCase().includes(input) ? '' : 'none';
      }
    }
  };

  const renderTable = (txArray) => {
    const tbody = getId('txBody');
    if (!txArray || txArray.length === 0) {
      getId('txCount').textContent = '(0)';
      tbody.innerHTML = '<tr><td colspan="4" class="no-tx">Chưa ghi nhận phương tiện</td></tr>';
      return;
    }

    getId('txCount').textContent = `(${txArray.length})`;
    let html = '';
    
    txArray.forEach((row, idx) => {
      const feeVND = row.fee === 0 ? '—' : Number(row.fee).toLocaleString('vi-VN');
      const minText = row.min === 0 ? '—' : `${row.min} phút`;
      html += `
        <tr>
          <td>${idx + 1}</td>
          <td class="td-uid">${row.uid}</td>
          <td>${minText}</td>
          <td>${feeVND}</td>
        </tr>
      `;
    });
    
    tbody.innerHTML = html;
    searchTable(); 
  };

  let wsClient;
  let reconnectTimer;

  const updateConnectionStatus = (isConnected) => {
    getId('cDot').className = `dot ${isConnected ? 'ok' : 'err'}`;
    getId('cTxt').textContent = isConnected ? 'Đã kết nối' : 'Mất kết nối - đang thử lại...';
  };

  const connectSocket = () => {
    wsClient = new WebSocket(`ws://${location.hostname}/ws`);

    wsClient.onopen = () => {
      updateConnectionStatus(true);
      if (reconnectTimer) clearTimeout(reconnectTimer);
    };

    wsClient.onmessage = (event) => {
      try { renderUI(JSON.parse(event.data)); } 
      catch(error) { console.error('Loi doc JSON:', error); }
    };

    wsClient.onclose = () => {
      updateConnectionStatus(false);
      reconnectTimer = setTimeout(connectSocket, 3000);
    };

    wsClient.onerror = () => wsClient.close();
  };

  const fallbackAjax = () => {
    if (wsClient && wsClient.readyState === WebSocket.OPEN) return;
    fetch('/api')
      .then(res => res.json())
      .then(data => renderUI(data))
      .catch(err => console.log('Ajax Fallback Error'));
  };

  const currentIp = location.hostname || '192.168.x.x';
  getId('ipTxt').textContent = currentIp;
  getId('fIP').textContent = currentIp;
  
  updateConnectionStatus(false);
  connectSocket();
  setInterval(fallbackAjax, 6000);

</script>
</body>
</html>
)rawhtml";

#endif // INDEX_H