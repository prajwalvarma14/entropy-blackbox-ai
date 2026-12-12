import React from 'react';
import type { SeverityGrade, TrendDirection } from '../types/entropy';
import { gradeColor } from '../utils/telemetryEvaluator';

interface FramedPanelProps {
  children: React.ReactNode;
  className?: string;
  style?: React.CSSProperties;
  borderColor?: string;
  backgroundColor?: string;
  showCrosshairs?: boolean;
  onClick?: () => void;
}

export const EntropyFramedPanel: React.FC<FramedPanelProps> = ({
  children,
  className = '',
  style,
  borderColor,
  backgroundColor,
  showCrosshairs = true,
  onClick,
}) => {
  return (
    <div
      className={`framed-panel ${onClick ? 'is-clickable' : ''} ${className}`}
      style={{
        borderColor: borderColor ?? 'var(--entropy-border)',
        backgroundColor: backgroundColor ?? 'var(--entropy-surface)',
        ...style,
      }}
      onClick={onClick}
      role={onClick ? 'button' : undefined}
      tabIndex={onClick ? 0 : undefined}
      onKeyDown={
        onClick
          ? (e) => {
              if (e.key === 'Enter' || e.key === ' ') {
                e.preventDefault();
                onClick();
              }
            }
          : undefined
      }
    >
      {showCrosshairs && (
        <>
          <span className="crosshair crosshair-tl" />
          <span className="crosshair crosshair-tr" />
          <span className="crosshair crosshair-bl" />
          <span className="crosshair crosshair-br" />
        </>
      )}
      {children}
    </div>
  );
};

export const GradePill: React.FC<{ grade: SeverityGrade }> = ({ grade }) => {
  const color = gradeColor(grade);
  return (
    <span
      className="pill"
      style={{
        color,
        border: `1px solid ${color}`,
        background: `color-mix(in srgb, ${color} 14%, transparent)`,
      }}
    >
      {grade}
    </span>
  );
};

export const TrendBadge: React.FC<{ trend: TrendDirection }> = ({ trend }) => {
  const map: Record<TrendDirection, { label: string; color: string }> = {
    STABLE: { label: '↔ STABLE', color: 'var(--entropy-text-secondary)' },
    RISING: { label: '↑ RISING', color: 'var(--entropy-amber)' },
    FALLING: { label: '↓ FALLING', color: 'var(--entropy-nominal-green)' },
    UNSTABLE: { label: '⚡ UNSTABLE', color: 'var(--entropy-orange)' },
  };
  const item = map[trend];
  return (
    <span
      className="pill"
      style={{
        color: item.color,
        background: 'var(--entropy-surface-dark)',
        border: '1px solid var(--entropy-border)',
      }}
    >
      {item.label}
    </span>
  );
};

export const ValidFlagsDots: React.FC<{ flags: number; showLabels?: boolean }> = ({
  flags,
  showLabels = true,
}) => {
  const labels = ['T', 'Vib', 'V', 'I', 'Acc'];
  return (
    <div style={{ display: 'flex', alignItems: 'center', gap: showLabels ? 10 : 4, flexWrap: 'wrap' }}>
      {labels.map((lbl, bit) => {
        const active = (flags & (1 << bit)) !== 0;
        return (
          <div key={lbl} style={{ display: 'flex', alignItems: 'center', gap: 4 }}>
            <span
              style={{
                width: 7,
                height: 7,
                borderRadius: '50%',
                backgroundColor: active
                  ? 'var(--entropy-nominal-green)'
                  : 'rgba(112, 118, 128, 0.35)',
                boxShadow: active ? '0 0 6px rgba(45, 212, 191, 0.5)' : 'none',
              }}
            />
            {showLabels && (
              <span
                className="t-micro"
                style={{
                  color: active ? 'var(--entropy-text-body)' : 'var(--entropy-text-muted)',
                }}
              >
                {lbl}
              </span>
            )}
          </div>
        );
      })}
      <span className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
        [0x{flags.toString(16).toUpperCase().padStart(2, '0')} / {flags}]
      </span>
    </div>
  );
};

export const LedIndicatorBar: React.FC<{ color: string }> = ({ color }) => (
  <span
    style={{
      display: 'inline-block',
      width: 18,
      height: 6,
      borderRadius: 1.5,
      backgroundColor: color,
      boxShadow: `0 0 8px ${color}`,
      flexShrink: 0,
    }}
  />
);

export const ConfidenceArcGauge: React.FC<{ confidence: number; accentColor: string }> = ({
  confidence,
  accentColor,
}) => {
  const clamped = Math.max(0, Math.min(1, confidence));
  const r = 19;
  const cx = 24;
  const cy = 24;
  const circumference = 2 * Math.PI * r;
  const arcLen = circumference * 0.75; // 270 deg
  const fillLen = arcLen * clamped;

  return (
    <div style={{ position: 'relative', width: 48, height: 48, flexShrink: 0 }}>
      <svg width={48} height={48} viewBox="0 0 48 48">
        <circle
          cx={cx}
          cy={cy}
          r={r}
          fill="none"
          stroke="var(--entropy-border)"
          strokeWidth={3.5}
          strokeLinecap="round"
          strokeDasharray={`${arcLen} ${circumference}`}
          transform={`rotate(135 ${cx} ${cy})`}
        />
        <circle
          cx={cx}
          cy={cy}
          r={r}
          fill="none"
          stroke={accentColor}
          strokeWidth={3.5}
          strokeLinecap="round"
          strokeDasharray={`${fillLen} ${circumference}`}
          transform={`rotate(135 ${cx} ${cy})`}
        />
      </svg>
      <div
        className="t-micro"
        style={{
          position: 'absolute',
          inset: 0,
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'center',
          fontWeight: 700,
          color: 'var(--entropy-text-primary)',
        }}
      >
        {Math.round(clamped * 100)}%
      </div>
    </div>
  );
};

export const MseRatioGaugeBar: React.FC<{ mseRatio: number }> = ({ mseRatio }) => {
  const clamped = Math.max(0, Math.min(3.0, mseRatio));
  const fillPct = (clamped / 3.0) * 100;
  const barColor =
    mseRatio >= 1.5
      ? 'var(--entropy-critical-red)'
      : mseRatio >= 1.0
        ? 'var(--entropy-amber)'
        : 'var(--entropy-nominal-green)';

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 5 }}>
      <div style={{ display: 'flex', justifyContent: 'space-between', gap: 8, flexWrap: 'wrap' }}>
        <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
          MSE RATIO: {mseRatio.toFixed(2)}×
        </span>
        <span className="t-micro" style={{ color: 'var(--entropy-orange-subtext)' }}>
          1.0× THRESHOLD (SCALE 0–3.0×)
        </span>
      </div>
      <div
        style={{
          position: 'relative',
          width: '100%',
          height: 9,
          borderRadius: 2,
          background: 'var(--entropy-surface-dark)',
        }}
      >
        <div
          style={{
            width: `${fillPct}%`,
            height: '100%',
            borderRadius: 2,
            background: barColor,
            transition: 'width 200ms ease',
          }}
        />
        <div
          style={{
            position: 'absolute',
            left: '33.333%',
            top: -2,
            bottom: -2,
            width: 2,
            background: 'var(--entropy-critical-red)',
          }}
          title="1.0x Threshold"
        />
      </div>
    </div>
  );
};

export const CriticalFaultBadge: React.FC<{ title: string; subtitle: string }> = ({
  title,
  subtitle,
}) => (
  <div className="critical-badge">
    <div className="critical-badge-inner">
      <div style={{ display: 'flex', alignItems: 'center', gap: 6 }}>
        <WarningTriangleIcon color="var(--entropy-orange)" size={13} />
        <span
          style={{
            color: 'var(--entropy-orange)',
            fontSize: 11.5,
            fontWeight: 700,
            letterSpacing: 0.7,
          }}
        >
          {title}
        </span>
      </div>
      <span
        style={{
          color: 'var(--entropy-orange-subtext)',
          fontSize: 9,
          letterSpacing: 0.4,
        }}
      >
        {subtitle}
      </span>
    </div>
  </div>
);

export const SensorSparklineSvg: React.FC<{
  samples: number[];
  color: string;
  height?: number;
}> = ({ samples, color, height = 24 }) => {
  if (samples.length < 2) {
    return (
      <div
        style={{
          height,
          display: 'flex',
          alignItems: 'center',
        }}
      >
        <span className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
          {samples.length === 1 ? 'SINGLE POINT' : 'AWAITING STREAM...'}
        </span>
      </div>
    );
  }

  const w = 220;
  const h = height;
  const minV = Math.min(...samples);
  const maxV = Math.max(...samples);
  const span = Math.max(0.0001, maxV - minV);
  const padY = h * 0.12;
  const usableH = Math.max(1, h - padY * 2);

  const pts = samples.map((val, idx) => {
    const x = (idx / Math.max(1, samples.length - 1)) * w;
    const norm = (val - minV) / span;
    const y = padY + (1 - norm) * usableH;
    return `${x.toFixed(1)},${y.toFixed(1)}`;
  });

  const linePoints = pts.join(' ');
  const fillPoints = `0,${h} ${linePoints} ${w},${h}`;
  const gradId = `sp-${color.replace(/[^a-zA-Z0-9]/g, '')}-${samples.length}`;

  return (
    <svg
      viewBox={`0 0 ${w} ${h}`}
      preserveAspectRatio="none"
      style={{ width: '100%', height, display: 'block' }}
    >
      <defs>
        <linearGradient id={gradId} x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stopColor={color} stopOpacity="0.32" />
          <stop offset="100%" stopColor={color} stopOpacity="0" />
        </linearGradient>
      </defs>
      <polygon points={fillPoints} fill={`url(#${gradId})`} />
      <polyline
        fill="none"
        stroke={color}
        strokeWidth="1.8"
        strokeLinecap="round"
        strokeLinejoin="round"
        points={linePoints}
      />
    </svg>
  );
};

export const SyncStatusChip: React.FC<{
  status: 'LIVE' | 'SYNCING' | 'PAUSED' | 'ERROR';
  label: string;
  onClick?: () => void;
}> = ({ status, label, onClick }) => {
  const colorMap = {
    LIVE: 'var(--entropy-nominal-green)',
    SYNCING: 'var(--entropy-amber)',
    PAUSED: 'var(--entropy-text-muted)',
    ERROR: 'var(--entropy-critical-red)',
  };
  const color = colorMap[status];

  return (
    <button
      type="button"
      onClick={onClick}
      className="pill"
      style={{
        color,
        border: `1px solid ${color}`,
        background: `color-mix(in srgb, ${color} 14%, transparent)`,
        cursor: onClick ? 'pointer' : 'default',
        fontFamily: 'var(--font-mono)',
      }}
    >
      {label}
    </button>
  );
};

/* Crisp geometric HUD SVG icons matching EntropyChrome.kt */
export const MicrochipIcon: React.FC<{ color?: string; size?: number }> = ({
  color = 'var(--entropy-text-secondary)',
  size = 20,
}) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth="1.6">
    <rect x="6" y="6" width="12" height="12" rx="2" />
    <rect x="9" y="9" width="6" height="6" />
    <path d="M9 6V3M12 6V3M15 6V3M9 21v-3M12 21v-3M15 21v-3M6 9H3M6 12H3M6 15H3M21 9h-3M21 12h-3M21 15h-3" />
  </svg>
);

export const WarningTriangleIcon: React.FC<{ color?: string; size?: number }> = ({
  color = 'var(--entropy-orange)',
  size = 14,
}) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill={color}>
    <path d="M12 2.5L22.5 20.5H1.5L12 2.5Z" />
    <rect x="11.1" y="8.5" width="1.8" height="6.2" rx="0.9" fill="#1F120D" />
    <circle cx="12" cy="17.6" r="1.1" fill="#1F120D" />
  </svg>
);

export const NavPulseIcon: React.FC<{ color: string; size?: number }> = ({ color, size = 16 }) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
    <polyline points="2 13 7 13 10 5 14 19 17 10 19 13 22 13" />
  </svg>
);

export const NavChartIcon: React.FC<{ color: string; size?: number }> = ({ color, size = 16 }) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
    <path d="M3 4v16h18" />
    <polyline points="6 16 11 11 15 14 21 6" />
  </svg>
);

export const NavAlertIcon: React.FC<{ color: string; size?: number }> = ({ color, size = 16 }) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth="1.8" strokeLinejoin="round">
    <path d="M12 3L21 20H3L12 3Z" />
    <line x1="12" y1="9.5" x2="12" y2="14" strokeLinecap="round" />
    <circle cx="12" cy="17" r="0.9" fill={color} />
  </svg>
);

export const DevTerminalIcon: React.FC<{ color: string; size?: number }> = ({ color, size = 16 }) => (
  <svg width={size} height={size} viewBox="0 0 24 24" fill="none" stroke={color} strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
    <rect x="3" y="4" width="18" height="16" rx="2" />
    <polyline points="7 9 10 12 7 15" />
    <line x1="12" y1="15" x2="17" y2="15" />
  </svg>
);
