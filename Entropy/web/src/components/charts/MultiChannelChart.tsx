import React, { useEffect, useRef, useState } from 'react';
import type { TelemetrySampleRow } from '../../types/entropy';

export interface SeriesConfig {
  key: string;
  label: string;
  color: string;
  unit: string;
  decimals: number;
  accessor: (s: TelemetrySampleRow) => number | null;
}

interface MultiChannelChartProps {
  samples: TelemetrySampleRow[];
  series: SeriesConfig[];
  height?: number;
  title?: string;
}

export const MultiChannelChart: React.FC<MultiChannelChartProps> = ({
  samples,
  series,
  height = 200,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const containerRef = useRef<HTMLDivElement | null>(null);
  const [dims, setDims] = useState({ width: 640, height });
  const [hoverIdx, setHoverIdx] = useState<number | null>(null);
  const [enabledKeys, setEnabledKeys] = useState<Record<string, boolean>>(() =>
    Object.fromEntries(series.map((s) => [s.key, true]))
  );

  useEffect(() => {
    setEnabledKeys((prev) => {
      const next: Record<string, boolean> = {};
      for (const s of series) {
        next[s.key] = prev[s.key] ?? true;
      }
      return next;
    });
  }, [series]);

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

  const activeSeries = series.filter((s) => enabledKeys[s.key]);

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

    const leftPad = 46;
    const rightPad = 12;
    const topPad = 12;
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
        ctx.arc(gx, gy, 0.8, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    ctx.strokeStyle = '#474D56';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(plotLeft, plotTop);
    ctx.lineTo(plotLeft, plotBottom);
    ctx.lineTo(plotRight, plotBottom);
    ctx.stroke();

    if (samples.length < 2 || activeSeries.length === 0) {
      ctx.fillStyle = '#707680';
      ctx.font = '11px JetBrains Mono, monospace';
      ctx.fillText('NO DATA FOR SELECTED CHANNELS', plotLeft + 12, (plotTop + plotBottom) / 2);
      return;
    }

    // Gather all numeric values across active series
    const allVals: number[] = [];
    for (const s of activeSeries) {
      for (const row of samples) {
        const v = s.accessor(row);
        if (typeof v === 'number' && Number.isFinite(v)) allVals.push(v);
      }
    }

    if (allVals.length < 2) {
      ctx.fillStyle = '#707680';
      ctx.font = '11px JetBrains Mono, monospace';
      ctx.fillText('CHANNELS UNWIRED / NULL IN SESSION', plotLeft + 12, (plotTop + plotBottom) / 2);
      return;
    }

    const minRaw = Math.min(...allVals);
    const maxRaw = Math.max(...allVals);
    const pad = Math.max(0.05, (maxRaw - minRaw) * 0.12);
    const minY = minRaw - pad;
    const maxY = maxRaw + pad;
    const span = Math.max(0.0001, maxY - minY);
    const yFor = (v: number) => plotBottom - ((v - minY) / span) * plotHeight;

    // Zero line if 0 is inside bounds
    if (0 >= minY && 0 <= maxY) {
      const y0 = yFor(0);
      ctx.strokeStyle = '#2D323A';
      ctx.beginPath();
      ctx.moveTo(plotLeft, y0);
      ctx.lineTo(plotRight, y0);
      ctx.stroke();
    }

    // Y labels
    ctx.fillStyle = '#979DA8';
    ctx.font = '9px JetBrains Mono, monospace';
    ctx.textBaseline = 'middle';
    const dec = activeSeries[0]?.decimals ?? 2;
    ctx.fillText(maxY.toFixed(dec), 2, plotTop + 4);
    ctx.fillText(((minY + maxY) / 2).toFixed(dec), 2, (plotTop + plotBottom) / 2);
    ctx.fillText(minY.toFixed(dec), 2, plotBottom - 2);

    const firstTs = samples[0].phone_time ?? samples[0].device_timestamp ?? '';
    const lastTs =
      samples[samples.length - 1].phone_time ?? samples[samples.length - 1].device_timestamp ?? '';
    ctx.textBaseline = 'top';
    ctx.fillText(firstTs, plotLeft, plotBottom + 5);
    const lastW = ctx.measureText(lastTs).width;
    ctx.fillText(lastTs, plotRight - lastW, plotBottom + 5);

    const denom = Math.max(1, samples.length - 1);

    for (const s of activeSeries) {
      ctx.strokeStyle = s.color;
      ctx.lineWidth = 1.75;
      ctx.lineCap = 'round';
      ctx.lineJoin = 'round';
      ctx.beginPath();
      let started = false;
      samples.forEach((row, idx) => {
        const v = s.accessor(row);
        if (typeof v !== 'number' || !Number.isFinite(v)) {
          started = false;
          return;
        }
        const x = plotLeft + (idx / denom) * plotWidth;
        const y = yFor(v);
        if (!started) {
          ctx.moveTo(x, y);
          started = true;
        } else {
          ctx.lineTo(x, y);
        }
      });
      ctx.stroke();
    }

    if (hoverIdx !== null && samples[hoverIdx]) {
      const hx = plotLeft + (hoverIdx / denom) * plotWidth;
      ctx.save();
      ctx.strokeStyle = 'rgba(216, 221, 229, 0.5)';
      ctx.setLineDash([4, 4]);
      ctx.beginPath();
      ctx.moveTo(hx, plotTop);
      ctx.lineTo(hx, plotBottom);
      ctx.stroke();
      ctx.restore();

      for (const s of activeSeries) {
        const v = s.accessor(samples[hoverIdx]);
        if (typeof v === 'number' && Number.isFinite(v)) {
          ctx.fillStyle = s.color;
          ctx.beginPath();
          ctx.arc(hx, yFor(v), 3.3, 0, Math.PI * 2);
          ctx.fill();
        }
      }
    }
  }, [dims, samples, activeSeries, hoverIdx]);

  const handlePointerMove = (e: React.PointerEvent<HTMLCanvasElement>) => {
    if (samples.length < 2) return;
    const rect = e.currentTarget.getBoundingClientRect();
    const x = e.clientX - rect.left;
    const plotLeft = 46;
    const plotWidth = Math.max(1, rect.width - 58);
    const ratio = Math.max(0, Math.min(1, (x - plotLeft) / plotWidth));
    setHoverIdx(Math.round(ratio * (samples.length - 1)));
  };

  const hovered = hoverIdx !== null ? samples[hoverIdx] : null;

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 8 }}>
      <div style={{ display: 'flex', flexWrap: 'wrap', gap: 6, alignItems: 'center' }}>
        {series.map((s) => {
          const on = enabledKeys[s.key];
          return (
            <button
              key={s.key}
              type="button"
              onClick={() => setEnabledKeys((prev) => ({ ...prev, [s.key]: !prev[s.key] }))}
              className="pill"
              style={{
                cursor: 'pointer',
                fontFamily: 'var(--font-mono)',
                color: on ? s.color : 'var(--entropy-text-muted)',
                border: `1px solid ${on ? s.color : 'var(--entropy-border)'}`,
                background: on ? 'var(--entropy-surface-dark)' : 'transparent',
              }}
            >
              <span
                style={{
                  width: 7,
                  height: 7,
                  borderRadius: '50%',
                  background: on ? s.color : 'var(--entropy-text-muted)',
                }}
              />
              {s.label}
            </button>
          );
        })}
      </div>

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
              display: 'flex',
              gap: 8,
              flexWrap: 'wrap',
              pointerEvents: 'none',
            }}
          >
            <span>{hovered.phone_time ?? hovered.device_timestamp ?? `#${hovered.id}`}</span>
            {activeSeries.map((s) => {
              const v = s.accessor(hovered);
              return (
                <span key={s.key} style={{ color: s.color, fontWeight: 700 }}>
                  {s.label}: {typeof v === 'number' ? `${v.toFixed(s.decimals)}${s.unit}` : '—'}
                </span>
              );
            })}
          </div>
        )}
      </div>
    </div>
  );
};
