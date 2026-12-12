import React, { useEffect, useRef, useState } from 'react';
import type { TelemetrySampleRow } from '../../types/entropy';
import { normalizeGrade } from '../../utils/telemetryEvaluator';

interface TemperatureRollingChartProps {
  samples: TelemetrySampleRow[];
  height?: number;
}

export const TemperatureRollingChart: React.FC<TemperatureRollingChartProps> = ({
  samples,
  height = 210,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const containerRef = useRef<HTMLDivElement | null>(null);
  const [dims, setDims] = useState({ width: 640, height });
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);

  const points = samples.filter((s) => typeof s.temperature_c === 'number');

  useEffect(() => {
    const el = containerRef.current;
    if (!el) return;
    const ro = new ResizeObserver((entries) => {
      for (const entry of entries) {
        setDims({ width: Math.max(280, Math.floor(entry.contentRect.width)), height });
      }
    });
    ro.observe(el);
    return () => ro.disconnect();
  }, [height]);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const dpr = window.devicePixelRatio || 1;
    canvas.width = dims.width * dpr;
    canvas.height = dims.height * dpr;
    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    ctx.scale(dpr, dpr);
    ctx.clearRect(0, 0, dims.width, dims.height);

    const leftPad = 42;
    const rightPad = 14;
    const topPad = 14;
    const bottomPad = 20;
    const plotLeft = leftPad;
    const plotRight = dims.width - rightPad;
    const plotTop = topPad;
    const plotBottom = dims.height - bottomPad;
    const plotWidth = Math.max(1, plotRight - plotLeft);
    const plotHeight = Math.max(1, plotBottom - plotTop);

    // Dot-matrix background grid
    ctx.fillStyle = '#252A32';
    for (let gx = plotLeft + 10; gx < plotRight; gx += 10) {
      for (let gy = plotTop + 10; gy < plotBottom; gy += 10) {
        ctx.beginPath();
        ctx.arc(gx, gy, 0.85, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    ctx.strokeStyle = '#474D56';
    ctx.lineWidth = 1.1;
    ctx.beginPath();
    ctx.moveTo(plotLeft, plotTop);
    ctx.lineTo(plotLeft, plotBottom);
    ctx.lineTo(plotRight, plotBottom);
    ctx.stroke();

    if (points.length === 0) {
      ctx.fillStyle = '#707680';
      ctx.font = '11px JetBrains Mono, monospace';
      ctx.fillText('NO TEMPERATURE SAMPLES IN WINDOW', plotLeft + 12, (plotTop + plotBottom) / 2);
      return;
    }

    const temps = points.map((p) => p.temperature_c as number);
    const minRaw = Math.min(...temps);
    const maxRaw = Math.max(...temps);
    // Exact app logic: 5°C padding above max and below min (minimum Y = 20°C)
    const minY = Math.max(15, Math.min(20, minRaw - 5));
    const maxY = Math.max(minY + 10, maxRaw > 85 ? Math.max(110, maxRaw + 5) : maxRaw + 5);
    const span = Math.max(1, maxY - minY);

    const yFor = (t: number) => plotBottom - ((t - minY) / span) * plotHeight;

    // 95°C Warning & 105°C Overheat dashed reference lines
    if (95 >= minY && 95 <= maxY) {
      const yWarn = yFor(95);
      ctx.save();
      ctx.strokeStyle = '#F59E0B';
      ctx.lineWidth = 1.2;
      ctx.setLineDash([8, 6]);
      ctx.beginPath();
      ctx.moveTo(plotLeft, yWarn);
      ctx.lineTo(plotRight, yWarn);
      ctx.stroke();
      ctx.restore();
      ctx.fillStyle = '#F59E0B';
      ctx.font = 'bold 9px JetBrains Mono, monospace';
      ctx.fillText('95°C Warning', plotLeft + 6, yWarn - 5);
    }

    if (105 >= minY && 105 <= maxY) {
      const yCrit = yFor(105);
      ctx.save();
      ctx.strokeStyle = '#EF4444';
      ctx.lineWidth = 1.2;
      ctx.setLineDash([8, 6]);
      ctx.beginPath();
      ctx.moveTo(plotLeft, yCrit);
      ctx.lineTo(plotRight, yCrit);
      ctx.stroke();
      ctx.restore();
      ctx.fillStyle = '#EF4444';
      ctx.font = 'bold 9px JetBrains Mono, monospace';
      ctx.fillText('105°C Overheat', plotLeft + 6, yCrit - 5);
    }

    // Y-axis labels
    ctx.fillStyle = '#979DA8';
    ctx.font = '9.5px JetBrains Mono, monospace';
    ctx.textBaseline = 'middle';
    ctx.fillText(`${Math.round(maxY)}°`, 4, plotTop + 2);
    ctx.fillText(`${Math.round((minY + maxY) / 2)}°`, 4, (plotTop + plotBottom) / 2);
    ctx.fillText(`${Math.round(minY)}°`, 4, plotBottom - 2);

    // X-axis first/last timestamp
    const firstTs = points[0].phone_time ?? points[0].device_timestamp ?? '';
    const lastTs = points[points.length - 1].phone_time ?? points[points.length - 1].device_timestamp ?? '';
    ctx.textBaseline = 'top';
    ctx.fillText(firstTs, plotLeft, plotBottom + 5);
    const lastW = ctx.measureText(lastTs).width;
    ctx.fillText(lastTs, plotRight - lastW, plotBottom + 5);

    const denom = Math.max(1, points.length - 1);
    const coords = points.map((p, idx) => ({
      x: plotLeft + (idx / denom) * plotWidth,
      y: yFor(p.temperature_c as number),
      sample: p,
    }));

    // Line stroke
    ctx.strokeStyle = '#FF5A1F';
    ctx.lineWidth = 2;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    ctx.beginPath();
    coords.forEach((pt, idx) => (idx === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y)));
    ctx.stroke();

    // Red anomaly dots
    coords.forEach((pt) => {
      const grade = normalizeGrade(pt.sample.grade);
      if (grade !== 'NORMAL' || pt.sample.is_anomaly) {
        ctx.fillStyle = '#EF4444';
        ctx.beginPath();
        ctx.arc(pt.x, pt.y, 3.4, 0, Math.PI * 2);
        ctx.fill();
      }
    });

    // Floating current temp label on rightmost point
    const lastPt = coords[coords.length - 1];
    const curLabel = `${(lastPt.sample.temperature_c as number).toFixed(1)}°C`;
    ctx.fillStyle = '#F2F4F7';
    ctx.font = 'bold 10px JetBrains Mono, monospace';
    ctx.textBaseline = 'bottom';
    const labelW = ctx.measureText(curLabel).width;
    ctx.fillText(
      curLabel,
      Math.max(plotLeft + 4, lastPt.x - labelW - 6),
      Math.max(plotTop + 12, lastPt.y - 6)
    );

    if (hoverIdx !== null && coords[hoverIdx]) {
      const hp = coords[hoverIdx];
      ctx.save();
      ctx.strokeStyle = 'rgba(216, 221, 229, 0.5)';
      ctx.setLineDash([4, 4]);
      ctx.beginPath();
      ctx.moveTo(hp.x, plotTop);
      ctx.lineTo(hp.x, plotBottom);
      ctx.stroke();
      ctx.restore();

      ctx.fillStyle = '#F2F4F7';
      ctx.beginPath();
      ctx.arc(hp.x, hp.y, 3.8, 0, Math.PI * 2);
      ctx.fill();
    }
  }, [dims, points, hoverIdx]);

  const handlePointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (points.length < 2) return;
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const plotLeft = 42;
    const plotWidth = Math.max(1, rect.width - 56);
    const ratio = Math.max(0, Math.min(1, (x - plotLeft) / plotWidth));
    setHoverIdx(Math.round(ratio * (points.length - 1)));
  };

  const hovered = hoverIdx !== null ? points[hoverIdx] : null;

  return (
    <div ref={containerRef} style={{ position: 'relative', width: '100%' }}>
      <canvas
        ref={canvasRef}
        style={{ width: '100%', height: dims.height, display: 'block', cursor: 'crosshair' }}
        onPointerMove={handlePointerMove}
        onPointerLeave={() => setHoverIdx(null)}
      />
      {hovered && (
        <div
          className="t-micro"
          style={{
            position: 'absolute',
            top: 4,
            right: 12,
            background: 'rgba(13, 14, 17, 0.92)',
            border: '1px solid var(--entropy-border)',
            borderRadius: 3,
            padding: '4px 8px',
            pointerEvents: 'none',
          }}
        >
          #{hovered.id} • {hovered.phone_time ?? hovered.device_timestamp ?? '—'} •{' '}
          <strong style={{ color: 'var(--entropy-orange)' }}>
            {(hovered.temperature_c ?? 0).toFixed(1)}°C
          </strong>
        </div>
      )}
    </div>
  );
};
