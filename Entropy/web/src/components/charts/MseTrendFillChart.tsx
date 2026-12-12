import React, { useEffect, useRef, useState } from 'react';
import type { TelemetrySampleRow } from '../../types/entropy';

interface MseTrendFillChartProps {
  samples: TelemetrySampleRow[];
  threshold: number;
  height?: number;
}

export const MseTrendFillChart: React.FC<MseTrendFillChartProps> = ({
  samples,
  threshold,
  height = 185,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const containerRef = useRef<HTMLDivElement | null>(null);
  const [dims, setDims] = useState({ width: 640, height });
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);

  const points = samples.filter((s) => typeof s.mse === 'number');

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
    const rightPad = 10;
    const topPad = 12;
    const bottomPad = 18;
    const plotLeft = leftPad;
    const plotRight = dims.width - rightPad;
    const plotTop = topPad;
    const plotBottom = dims.height - bottomPad;
    const plotWidth = Math.max(1, plotRight - plotLeft);
    const plotHeight = Math.max(1, plotBottom - plotTop);

    ctx.strokeStyle = '#474D56';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(plotLeft, plotTop);
    ctx.lineTo(plotLeft, plotBottom);
    ctx.lineTo(plotRight, plotBottom);
    ctx.stroke();

    if (points.length < 2) {
      ctx.fillStyle = '#707680';
      ctx.font = '11px JetBrains Mono, monospace';
      ctx.fillText('NEED ≥2 MSE SAMPLES', plotLeft + 12, (plotTop + plotBottom) / 2);
      return;
    }

    const values = points.map((p) => p.mse as number);
    const maxMse = Math.max(threshold * 1.5, Math.max(...values) * 1.15, 0.01);
    const yFor = (v: number) => plotBottom - Math.max(0, Math.min(1, v / maxMse)) * plotHeight;

    const yThr = yFor(threshold);
    const denom = Math.max(1, values.length - 1);

    const coords = values.map((v, idx) => ({
      x: plotLeft + (idx / denom) * plotWidth,
      y: yFor(v),
      val: v,
    }));

    // Y-axis max/0 labels
    ctx.fillStyle = '#979DA8';
    ctx.font = '9px JetBrains Mono, monospace';
    ctx.textBaseline = 'middle';
    ctx.fillText(maxMse >= 1 ? maxMse.toFixed(1) : maxMse.toFixed(4), 2, plotTop + 4);
    ctx.fillText('0', leftPad - 14, plotBottom);

    // Green fill below threshold
    const greenGrad = ctx.createLinearGradient(0, yThr, 0, plotBottom);
    greenGrad.addColorStop(0, 'rgba(45, 212, 191, 0.28)');
    greenGrad.addColorStop(1, 'rgba(45, 212, 191, 0)');
    ctx.fillStyle = greenGrad;
    ctx.beginPath();
    ctx.moveTo(coords[0].x, plotBottom);
    coords.forEach((pt) => ctx.lineTo(pt.x, Math.max(pt.y, yThr)));
    ctx.lineTo(coords[coords.length - 1].x, plotBottom);
    ctx.closePath();
    ctx.fill();

    // Red fill above threshold
    const redGrad = ctx.createLinearGradient(0, plotTop, 0, yThr);
    redGrad.addColorStop(0, 'rgba(239, 68, 68, 0.36)');
    redGrad.addColorStop(1, 'rgba(239, 68, 68, 0.08)');
    ctx.fillStyle = redGrad;
    ctx.beginPath();
    ctx.moveTo(coords[0].x, yThr);
    coords.forEach((pt) => ctx.lineTo(pt.x, Math.min(pt.y, yThr)));
    ctx.lineTo(coords[coords.length - 1].x, yThr);
    ctx.closePath();
    ctx.fill();

    // Orange trend line
    ctx.strokeStyle = '#FF5A1F';
    ctx.lineWidth = 1.9;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    ctx.beginPath();
    coords.forEach((pt, idx) => (idx === 0 ? ctx.moveTo(pt.x, pt.y) : ctx.lineTo(pt.x, pt.y)));
    ctx.stroke();

    // Red dashed threshold line
    ctx.save();
    ctx.strokeStyle = '#EF4444';
    ctx.lineWidth = 1.2;
    ctx.setLineDash([8, 6]);
    ctx.beginPath();
    ctx.moveTo(plotLeft, yThr);
    ctx.lineTo(plotRight, yThr);
    ctx.stroke();
    ctx.restore();

    ctx.fillStyle = '#EF4444';
    ctx.font = 'bold 9px JetBrains Mono, monospace';
    ctx.textBaseline = 'bottom';
    const lbl = 'THRESHOLD';
    const lblW = ctx.measureText(lbl).width;
    ctx.fillText(lbl, plotRight - lblW - 4, Math.max(plotTop + 10, yThr - 3));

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
      ctx.arc(hp.x, hp.y, 3.6, 0, Math.PI * 2);
      ctx.fill();
    }
  }, [dims, points, threshold, hoverIdx]);

  const handlePointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (points.length < 2) return;
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const plotLeft = 42;
    const plotWidth = Math.max(1, rect.width - 52);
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
            left: 50,
            background: 'rgba(13, 14, 17, 0.92)',
            border: '1px solid var(--entropy-border)',
            borderRadius: 3,
            padding: '4px 8px',
            pointerEvents: 'none',
          }}
        >
          #{hovered.id} • {hovered.phone_time ?? hovered.device_timestamp ?? '—'} • MSE{' '}
          <strong style={{ color: 'var(--entropy-orange)' }}>
            {(hovered.mse ?? 0).toFixed(4)}
          </strong>
        </div>
      )}
    </div>
  );
};
