import React, { useEffect, useRef, useState } from 'react';
import type { TelemetrySampleRow } from '../../types/entropy';

interface MseOscilloscopeChartProps {
  samples: TelemetrySampleRow[];
  threshold: number;
  height?: number;
}

export const MseOscilloscopeChart: React.FC<MseOscilloscopeChartProps> = ({
  samples,
  threshold,
  height = 220,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const containerRef = useRef<HTMLDivElement | null>(null);
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);
  const [dims, setDims] = useState({ width: 720, height });

  const msePoints = samples.filter((s) => typeof s.mse === 'number');

  useEffect(() => {
    const el = containerRef.current;
    if (!el) return;
    const ro = new ResizeObserver((entries) => {
      for (const entry of entries) {
        const w = Math.max(280, Math.floor(entry.contentRect.width));
        setDims({ width: w, height });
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

    const leftPad = 34;
    const rightPad = 10;
    const topPad = 14;
    const bottomPad = 24;

    const plotLeft = leftPad;
    const plotRight = dims.width - rightPad;
    const plotTop = topPad;
    const plotBottom = dims.height - bottomPad;
    const plotWidth = Math.max(1, plotRight - plotLeft);
    const plotHeight = Math.max(1, plotBottom - plotTop);
    const midY = plotTop + plotHeight * 0.5;
    const midX = plotLeft + plotWidth * 0.5;

    // 1. Dot-matrix background grid inside plot region (#252A32)
    ctx.fillStyle = '#252A32';
    const dotStep = 10;
    for (let gx = plotLeft + 5; gx < plotRight; gx += dotStep) {
      for (let gy = plotTop + 5; gy < plotBottom; gy += dotStep) {
        ctx.beginPath();
        ctx.arc(gx, gy, 0.9, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // 2. Horizontal center zero-line
    ctx.strokeStyle = '#2D323A';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(plotLeft, midY);
    ctx.lineTo(plotRight, midY);
    ctx.stroke();

    // 3. Left Y-axis & Bottom X-axis lines
    ctx.strokeStyle = '#474D56';
    ctx.lineWidth = 1.2;
    ctx.beginPath();
    ctx.moveTo(plotLeft, plotTop);
    ctx.lineTo(plotLeft, plotBottom);
    ctx.lineTo(plotRight, plotBottom);
    ctx.stroke();

    // Y ticks
    const yTicks = 12;
    for (let i = 0; i <= yTicks; i++) {
      const ty = plotTop + (plotHeight * i) / yTicks;
      const half = i % 3 === 0 ? 3.5 : 2;
      ctx.beginPath();
      ctx.moveTo(plotLeft - half, ty);
      ctx.lineTo(plotLeft + half, ty);
      ctx.stroke();
    }

    // Center vertical DELTA ruler axis
    ctx.strokeStyle = '#2D323A';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(midX, plotTop);
    ctx.lineTo(midX, plotBottom);
    ctx.stroke();

    ctx.strokeStyle = 'rgba(71, 77, 86, 0.8)';
    const centerTicks = 22;
    for (let i = 0; i <= centerTicks; i++) {
      const ty = plotTop + (plotHeight * i) / centerTicks;
      const half = i % 4 === 0 ? 4.5 : 2.2;
      ctx.beginPath();
      ctx.moveTo(midX - half, ty);
      ctx.lineTo(midX + half, ty);
      ctx.stroke();
    }

    // Bottom X-axis ticks
    ctx.strokeStyle = '#474D56';
    const xTicks = 16;
    for (let i = 0; i <= xTicks; i++) {
      const tx = plotLeft + (plotWidth * i) / xTicks;
      const half = i % 4 === 0 ? 3.5 : 2;
      ctx.beginPath();
      ctx.moveTo(tx, plotBottom - half);
      ctx.lineTo(tx, plotBottom + half);
      ctx.stroke();
    }

    // 4. Axis labels
    ctx.fillStyle = '#979DA8';
    ctx.font = '10px JetBrains Mono, monospace';
    ctx.textBaseline = 'middle';
    ctx.fillText('MSE', 2, plotTop + 2);
    ctx.fillText('0', leftPad - 14, plotBottom - 4);
    ctx.textBaseline = 'top';
    ctx.fillText('0', plotLeft, plotBottom + 6);
    const deltaText = 'DELTA';
    const deltaW = ctx.measureText(deltaText).width;
    ctx.fillText(deltaText, midX - deltaW / 2, plotBottom + 6);
    const freqText = '500Hz';
    const freqW = ctx.measureText(freqText).width;
    ctx.fillText(freqText, plotRight - freqW, plotBottom + 6);

    if (msePoints.length < 2) {
      ctx.fillStyle = '#707680';
      ctx.font = '11px JetBrains Mono, monospace';
      ctx.fillText('AWAITING MSE SAMPLES FROM SUPABASE...', plotLeft + 14, midY - 12);
      return;
    }

    const values = msePoints.map((s) => s.mse ?? 0);
    const maxObserved = Math.max(...values);
    const maxVal = Math.max(threshold * 3.0, maxObserved * 1.18, 0.05);

    // Top scale readout on Y-axis
    ctx.fillStyle = '#707680';
    ctx.font = '9px JetBrains Mono, monospace';
    ctx.textBaseline = 'middle';
    ctx.fillText(maxVal >= 1 ? maxVal.toFixed(1) : maxVal.toFixed(3), 2, plotTop + 14);

    // Threshold dashed line (if visible on scale)
    const thresholdNorm = Math.max(0, Math.min(1, threshold / maxVal));
    const thresholdY = plotBottom - thresholdNorm * (plotHeight * 0.92);
    ctx.save();
    ctx.strokeStyle = 'rgba(255, 90, 31, 0.48)';
    ctx.lineWidth = 1.1;
    ctx.setLineDash([7, 6]);
    ctx.beginPath();
    ctx.moveTo(plotLeft, thresholdY);
    ctx.lineTo(plotRight, thresholdY);
    ctx.stroke();
    ctx.restore();

    const coords = values.map((v, idx) => {
      const x = plotLeft + (idx / Math.max(1, values.length - 1)) * plotWidth;
      const norm = Math.max(0, Math.min(1, v / maxVal));
      const y = plotBottom - norm * (plotHeight * 0.92);
      return { x, y };
    });

    const head = coords[coords.length - 1];

    // Vertical cursor at head
    ctx.strokeStyle = 'rgba(255, 90, 31, 0.55)';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(head.x, plotTop);
    ctx.lineTo(head.x, plotBottom);
    ctx.stroke();

    // Outer glow stroke
    ctx.strokeStyle = 'rgba(255, 90, 31, 0.24)';
    ctx.lineWidth = 4.5;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    ctx.beginPath();
    coords.forEach((pt, i) => (i === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y)));
    ctx.stroke();

    // Crisp orange core trace
    ctx.strokeStyle = '#FF5A1F';
    ctx.lineWidth = 1.9;
    ctx.beginPath();
    coords.forEach((pt, i) => (i === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y)));
    ctx.stroke();

    // Glowing head dot
    const grad = ctx.createRadialGradient(head.x, head.y, 0, head.x, head.y, 8);
    grad.addColorStop(0, 'rgba(255, 90, 31, 0.75)');
    grad.addColorStop(1, 'rgba(255, 90, 31, 0)');
    ctx.fillStyle = grad;
    ctx.beginPath();
    ctx.arc(head.x, head.y, 8, 0, Math.PI * 2);
    ctx.fill();

    ctx.fillStyle = '#FF5A1F';
    ctx.beginPath();
    ctx.arc(head.x, head.y, 3, 0, Math.PI * 2);
    ctx.fill();

    // Engineer hover crosshair
    if (hoverIdx !== null && coords[hoverIdx]) {
      const hp = coords[hoverIdx];
      ctx.save();
      ctx.strokeStyle = 'rgba(216, 221, 229, 0.55)';
      ctx.lineWidth = 1;
      ctx.setLineDash([4, 4]);
      ctx.beginPath();
      ctx.moveTo(hp.x, plotTop);
      ctx.lineTo(hp.x, plotBottom);
      ctx.moveTo(plotLeft, hp.y);
      ctx.lineTo(plotRight, hp.y);
      ctx.stroke();
      ctx.restore();

      ctx.fillStyle = '#F2F4F7';
      ctx.beginPath();
      ctx.arc(hp.x, hp.y, 3.6, 0, Math.PI * 2);
      ctx.fill();
    }
  }, [dims, msePoints, threshold, hoverIdx]);

  const handlePointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (msePoints.length < 2) return;
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const plotLeft = 34;
    const plotWidth = Math.max(1, rect.width - 44);
    const ratio = Math.max(0, Math.min(1, (x - plotLeft) / plotWidth));
    const idx = Math.round(ratio * (msePoints.length - 1));
    setHoverIdx(idx);
  };

  const hovered = hoverIdx !== null ? msePoints[hoverIdx] : null;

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
            top: 6,
            right: 10,
            background: 'rgba(13, 14, 17, 0.92)',
            border: '1px solid var(--entropy-border)',
            borderRadius: 3,
            padding: '4px 8px',
            color: 'var(--entropy-text-primary)',
            pointerEvents: 'none',
          }}
        >
          #{hovered.id} • {hovered.phone_time ?? hovered.device_timestamp ?? '—'} • MSE{' '}
          <strong style={{ color: 'var(--entropy-orange)' }}>
            {(hovered.mse ?? 0).toFixed(4)}
          </strong>{' '}
          ({(hovered.mse_ratio ?? 0).toFixed(2)}×) • {hovered.grade ?? 'NORMAL'}
        </div>
      )}
    </div>
  );
};
