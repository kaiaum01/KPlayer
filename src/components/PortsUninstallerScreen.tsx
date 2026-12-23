import { forwardRef, useCallback, useEffect, useImperativeHandle, useMemo, useState } from 'react';
import {
  AlertTriangle,
  ArrowLeft,
  CheckCircle2,
  FolderOpen,
  Gamepad2,
  Loader2,
  RefreshCw,
  Search,
  Shield,
  Trash2,
  X,
} from 'lucide-react';
import { HeaderBar } from './HeaderBar';
import { rgbToRgba, themeHairline } from './R36SIcons';
import type { R36SButton } from './R36SControls';
import type { KpTheme } from '../themes';

export interface PortsUninstallerScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

interface PortEntry {
  id: string;
  name: string;
  desc: string;
  developer: string;
  genre: string;
  shName: string;
  shExists: boolean;
  folderName: string;
  folderExists: boolean;
  imageExists: boolean;
  imageUrl: string;
  inGamelist: boolean;
  protected: boolean;
  sizeBytes: number;
  filesCount: number;
  status: string;
  issues: string[];
}

interface Props {
  theme: KpTheme;
  locationLabel: string;
  onBack: () => void;
  onNotify?: (msg: string) => void;
}

type FilterMode = 'all' | 'ok' | 'issues' | 'protected';

function formatBytes(bytes: number): string {
  if (!Number.isFinite(bytes) || bytes <= 0) return '0 KB';
  if (bytes >= 1024 * 1024 * 1024) return `${(bytes / (1024 * 1024 * 1024)).toFixed(1)} GB`;
  if (bytes >= 1024 * 1024) return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
  return `${Math.max(1, Math.round(bytes / 1024))} KB`;
}

function PortThumb({ src, alt, theme }: { src: string; alt: string; theme: KpTheme }) {
  const [failed, setFailed] = useState(false);

  if (!src || failed) {
    return (
      <div
        className="w-24 h-[72px] sm:w-28 sm:h-[78px] rounded-lg shrink-0 flex items-center justify-center"
        style={{ backgroundColor: theme.elevated, color: theme.muted, border: `1px solid ${themeHairline(theme)}` }}
      >
        <Gamepad2 size={24} strokeWidth={1.7} />
      </div>
    );
  }

  return (
    <div
      className="w-24 h-[72px] sm:w-28 sm:h-[78px] rounded-lg shrink-0 overflow-hidden"
      style={{ backgroundColor: theme.elevated, border: `1px solid ${themeHairline(theme)}` }}
    >
      <img
        src={src}
        alt={alt}
        loading="lazy"
        onError={() => setFailed(true)}
        className="w-full h-full object-cover"
      />
    </div>
  );
}

export const PortsUninstallerScreen = forwardRef<PortsUninstallerScreenHandle, Props>(
  function PortsUninstallerScreen({ theme, locationLabel, onBack, onNotify }, ref) {
    const [ports, setPorts] = useState<PortEntry[]>([]);
    const [portsDir, setPortsDir] = useState('');
    const [gamelistFound, setGamelistFound] = useState(false);
    const [totalBytes, setTotalBytes] = useState(0);
    const [loading, setLoading] = useState(true);
    const [error, setError] = useState<string | null>(null);
    const [query, setQuery] = useState('');
    const [filter, setFilter] = useState<FilterMode>('all');
    const [selectedIdx, setSelectedIdx] = useState(0);
    const [confirmPort, setConfirmPort] = useState<PortEntry | null>(null);
    const [deleting, setDeleting] = useState(false);

    const loadPorts = useCallback(async () => {
      setLoading(true);
      setError(null);
      try {
        const res = await fetch('/api/ports/list', { cache: 'no-store' });
        const data = (await res.json()) as {
          ok?: boolean;
          error?: string;
          portsDir?: string;
          gamelistFound?: boolean;
          totalBytes?: number;
          ports?: PortEntry[];
        };
        if (!res.ok || !data.ok) {
          throw new Error(data.error || 'Falha ao ler a pasta ports.');
        }
        setPorts(data.ports ?? []);
        setPortsDir(data.portsDir ?? '');
        setGamelistFound(Boolean(data.gamelistFound));
        setTotalBytes(Number(data.totalBytes ?? 0));
      } catch (err) {
        setError(err instanceof Error ? err.message : 'Não foi possível verificar os ports.');
      } finally {
        setLoading(false);
      }
    }, []);

    useEffect(() => {
      void loadPorts();
    }, [loadPorts]);

    const filtered = useMemo(() => {
      const q = query.trim().toLowerCase();
      return ports.filter((p) => {
        if (filter === 'ok' && (p.protected || !p.shExists || !p.folderExists)) return false;
        if (filter === 'issues' && (p.protected || (p.shExists && p.folderExists && p.inGamelist && p.imageExists)))
          return false;
        if (filter === 'protected' && !p.protected) return false;
        if (!q) return true;
        return (
          p.name.toLowerCase().includes(q) ||
          p.desc.toLowerCase().includes(q) ||
          p.shName.toLowerCase().includes(q) ||
          p.folderName.toLowerCase().includes(q)
        );
      });
    }, [ports, filter, query]);

    useEffect(() => {
      setSelectedIdx((idx) => {
        if (filtered.length === 0) return 0;
        return Math.min(idx, filtered.length - 1);
      });
    }, [filtered.length]);

    const handleConfirmDelete = useCallback(async () => {
      if (!confirmPort || deleting) return;
      setDeleting(true);
      try {
        const res = await fetch('/api/ports/uninstall', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ id: confirmPort.id }),
        });
        const data = (await res.json()) as {
          ok?: boolean;
          error?: string;
          name?: string;
          freedBytes?: number;
        };
        if (!res.ok || !data.ok) {
          onNotify?.(data.error || 'Não foi possível desinstalar o port.');
        } else {
          onNotify?.(
            `${data.name ?? confirmPort.name} removido · ${formatBytes(Number(data.freedBytes ?? 0))} liberados`
          );
          setConfirmPort(null);
          await loadPorts();
        }
      } catch {
        onNotify?.('Erro de comunicação ao remover o port.');
      } finally {
        setDeleting(false);
      }
    }, [confirmPort, deleting, loadPorts, onNotify]);

    useImperativeHandle(
      ref,
      () => ({
        handleButton: (btn: R36SButton) => {
          if (confirmPort) {
            if (btn === 'A') {
              if (!deleting) setConfirmPort(null);
              return;
            }
            if (btn === 'B') {
              void handleConfirmDelete();
              return;
            }
            return;
          }
          if (btn === 'A') {
            onBack();
            return;
          }
          if (btn === 'X') {
            void loadPorts();
            return;
          }
          if (btn === 'UP' && filtered.length > 0) {
            setSelectedIdx((i) => (i + filtered.length - 1) % filtered.length);
            return;
          }
          if (btn === 'DOWN' && filtered.length > 0) {
            setSelectedIdx((i) => (i + 1) % filtered.length);
            return;
          }
          if (btn === 'B' && filtered.length > 0) {
            const target = filtered[selectedIdx];
            if (target?.protected) {
              onNotify?.('KPlayer e PortMaster são protegidos.');
            } else if (target) {
              setConfirmPort(target);
            }
          }
        },
      }),
      [confirmPort, deleting, filtered, handleConfirmDelete, loadPorts, onBack, onNotify, selectedIdx]
    );

    const issuesCount = useMemo(
      () =>
        ports.filter((p) => !p.protected && (!p.shExists || !p.folderExists || !p.inGamelist || !p.imageExists))
          .length,
      [ports]
    );

    const statusBadge = (label: string, ok: boolean, warn = false) => (
      <span
        className="inline-flex items-center gap-1 text-[10px] font-semibold px-1.5 py-0.5 rounded"
        style={{
          backgroundColor: ok
            ? rgbToRgba(theme.accent, 0.14)
            : warn
            ? 'rgba(245, 185, 70, 0.14)'
            : rgbToRgba(theme.text, 0.06),
          color: ok ? theme.accent : warn ? '#f5b946' : theme.muted,
        }}
      >
        {label} {ok ? 'OK' : '—'}
      </span>
    );

    const filterButtons: Array<{ id: FilterMode; label: string }> = [
      { id: 'all', label: `Todos (${ports.length})` },
      { id: 'ok', label: 'Completos' },
      { id: 'issues', label: `Pendências (${issuesCount})` },
      { id: 'protected', label: 'Protegidos' },
    ];

    return (
      <div
        className="flex h-full w-full flex-col relative overflow-hidden"
        style={{ backgroundColor: theme.bg, color: theme.text }}
      >
        <HeaderBar theme={theme} section="Desinstalador de Ports" location={locationLabel} />

        {/* Toolbar */}
        <div
          className="px-4 py-3 shrink-0 flex flex-col gap-2.5"
          style={{ backgroundColor: theme.panel, borderBottom: `1px solid ${themeHairline(theme)}` }}
        >
          <div className="flex items-center justify-between gap-2 flex-wrap">
            <div className="flex items-center gap-2.5 min-w-0">
              <button
                type="button"
                onClick={onBack}
                className="min-h-[34px] px-2.5 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer shrink-0 hover:brightness-115 transition-all"
                style={{ backgroundColor: theme.elevated, color: theme.text }}
              >
                <ArrowLeft size={14} />
                <span>Voltar</span>
              </button>
              <div className="min-w-0">
                <h1 className="text-[15px] font-bold leading-tight truncate">Desinstalador de Ports</h1>
                <p className="text-[11px] truncate tabular-nums" style={{ color: theme.muted }}>
                  {ports.length} {ports.length === 1 ? 'port' : 'ports'} · {formatBytes(totalBytes)} ·{' '}
                  {gamelistFound ? 'gamelist.xml verificado' : 'sem gamelist.xml'}
                  {portsDir ? ` · ${portsDir}` : ''}
                </p>
              </div>
            </div>

            <button
              type="button"
              onClick={() => void loadPorts()}
              disabled={loading}
              className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer shrink-0 hover:brightness-115 transition-all disabled:opacity-60"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${themeHairline(theme)}`,
              }}
            >
              <RefreshCw size={13} className={loading ? 'animate-spin' : ''} />
              <span>Verificar arquivos</span>
            </button>
          </div>

          <div className="flex flex-col sm:flex-row items-stretch sm:items-center gap-2">
            <div className="relative flex-1 min-w-0">
              <Search
                size={14}
                className="absolute left-3 top-1/2 -translate-y-1/2 pointer-events-none"
                style={{ color: theme.muted }}
              />
              <input
                type="text"
                value={query}
                onChange={(e) => setQuery(e.target.value)}
                placeholder="Buscar port, arquivo .sh ou pasta..."
                className="w-full min-h-[34px] rounded-lg pl-9 pr-8 text-xs outline-none"
                style={{
                  backgroundColor: theme.bg,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
              />
              {query && (
                <button
                  type="button"
                  aria-label="Limpar busca"
                  onClick={() => setQuery('')}
                  className="absolute right-2 top-1/2 -translate-y-1/2 p-1 rounded hover:bg-white/10 cursor-pointer"
                  style={{ color: theme.muted }}
                >
                  <X size={12} />
                </button>
              )}
            </div>

            <div className="flex items-center gap-1 overflow-x-auto shrink-0">
              {filterButtons.map((fb) => {
                const active = filter === fb.id;
                return (
                  <button
                    key={fb.id}
                    type="button"
                    onClick={() => setFilter(fb.id)}
                    className="min-h-[32px] px-2.5 rounded-lg text-[11px] font-semibold whitespace-nowrap cursor-pointer transition-colors"
                    style={
                      active
                        ? { backgroundColor: theme.accent, color: theme.accentFg ?? '#090a0d' }
                        : { backgroundColor: theme.elevated, color: theme.muted }
                    }
                  >
                    {fb.label}
                  </button>
                );
              })}
            </div>
          </div>
        </div>

        {/* List Content (Photo on Left + Caption & Verification on Right) */}
        <div className="flex-1 overflow-y-auto px-4 py-3">
          {loading ? (
            <div className="h-full min-h-[220px] flex flex-col items-center justify-center gap-2.5 text-center">
              <Loader2 size={26} className="animate-spin" style={{ color: theme.accent }} />
              <p className="text-sm font-semibold">Lendo pasta ports e gamelist.xml...</p>
              <p className="text-xs" style={{ color: theme.muted }}>
                Verificando scripts .sh, pastas, capas e tamanhos
              </p>
            </div>
          ) : error ? (
            <div className="h-full min-h-[220px] flex flex-col items-center justify-center gap-3 text-center">
              <AlertTriangle size={28} style={{ color: '#f5b946' }} />
              <p className="text-sm font-semibold">{error}</p>
              <button
                type="button"
                onClick={() => void loadPorts()}
                className="px-4 py-2 rounded-lg text-xs font-semibold cursor-pointer"
                style={{ backgroundColor: theme.accent, color: theme.accentFg ?? '#090a0d' }}
              >
                Tentar novamente
              </button>
            </div>
          ) : filtered.length === 0 ? (
            <div className="h-full min-h-[220px] flex flex-col items-center justify-center gap-2 text-center">
              <FolderOpen size={28} style={{ color: theme.muted }} />
              <p className="text-sm font-semibold">Nenhum port encontrado com este filtro</p>
              <p className="text-xs" style={{ color: theme.muted }}>
                {portsDir || 'Verifique o conteúdo da pasta ports.'}
              </p>
            </div>
          ) : (
            <div className="flex flex-col gap-2.5 pb-4">
              {filtered.map((port, idx) => {
                const isSelected = idx === selectedIdx;
                return (
                  <article
                    key={port.id}
                    onClick={() => setSelectedIdx(idx)}
                    className="rounded-xl p-3 flex items-center gap-3.5 transition-all"
                    style={{
                      backgroundColor: isSelected ? theme.elevated : theme.panel,
                      border: `1px solid ${isSelected ? theme.accent : themeHairline(theme)}`,
                    }}
                  >
                    <PortThumb src={port.imageUrl} alt={port.name} theme={theme} />

                    <div className="min-w-0 flex-1 flex flex-col gap-1">
                      <div className="flex items-center gap-2 min-w-0">
                        <h2
                          className="text-[14px] font-bold truncate"
                          style={{ color: isSelected ? theme.accent : theme.text }}
                        >
                          {port.name}
                        </h2>
                        {port.protected ? (
                          <span
                            className="inline-flex items-center gap-1 text-[10px] font-semibold px-1.5 py-0.5 rounded shrink-0"
                            style={{ backgroundColor: rgbToRgba(theme.text, 0.08), color: theme.muted }}
                          >
                            <Shield size={10} />
                            Protegido
                          </span>
                        ) : port.shExists && port.folderExists ? (
                          <CheckCircle2 size={13} className="shrink-0" style={{ color: theme.accent }} />
                        ) : (
                          <AlertTriangle size={13} className="shrink-0" style={{ color: '#f5b946' }} />
                        )}
                      </div>

                      <p className="text-[12px] leading-snug line-clamp-2" style={{ color: theme.muted }}>
                        {port.desc}
                      </p>

                      <div className="flex items-center gap-1.5 flex-wrap pt-0.5">
                        {statusBadge('.sh', port.shExists, !port.shExists)}
                        {statusBadge('Pasta', port.folderExists, !port.folderExists)}
                        {statusBadge('XML', port.inGamelist)}
                        {statusBadge('Capa', port.imageExists)}
                        <span className="text-[10.5px] tabular-nums ml-1" style={{ color: theme.muted }}>
                          {port.filesCount} {port.filesCount === 1 ? 'arquivo' : 'arquivos'} ·{' '}
                          {formatBytes(port.sizeBytes)}
                        </span>
                      </div>
                    </div>

                    <div className="shrink-0 flex flex-col items-end gap-1.5">
                      <span className="text-xs font-semibold tabular-nums" style={{ color: theme.text }}>
                        {formatBytes(port.sizeBytes)}
                      </span>
                      {port.protected ? (
                        <span
                          className="px-2.5 py-1.5 rounded-lg text-[11px] font-semibold"
                          style={{ backgroundColor: theme.bg, color: theme.muted }}
                        >
                          Sistema
                        </span>
                      ) : (
                        <button
                          type="button"
                          onClick={(e) => {
                            e.stopPropagation();
                            setSelectedIdx(idx);
                            setConfirmPort(port);
                          }}
                          className="min-h-[34px] px-3 rounded-lg inline-flex items-center gap-1.5 text-xs font-semibold cursor-pointer transition-colors hover:brightness-110"
                          style={{ backgroundColor: 'rgba(220, 60, 60, 0.18)', color: '#ff7a7a' }}
                        >
                          <Trash2 size={13} />
                          <span>Desinstalar</span>
                        </button>
                      )}
                    </div>
                  </article>
                );
              })}
            </div>
          )}
        </div>

        {/* Confirm Modal */}
        {confirmPort && (
          <div className="absolute inset-0 z-40 bg-black/75 flex items-center justify-center p-4">
            <div
              className="w-full max-w-md rounded-2xl p-5 flex flex-col gap-4 shadow-2xl"
              style={{ backgroundColor: theme.panel, border: `1px solid ${theme.accent}` }}
            >
              <div>
                <h3 className="text-base font-bold">Confirmar desinstalação</h3>
                <p className="text-sm font-semibold mt-1" style={{ color: theme.accent }}>
                  {confirmPort.name}
                </p>
              </div>

              <div
                className="rounded-xl p-3 text-xs flex flex-col gap-1.5"
                style={{ backgroundColor: theme.bg, border: `1px solid ${themeHairline(theme)}` }}
              >
                <div className="flex justify-between gap-2">
                  <span style={{ color: theme.muted }}>Script .sh:</span>
                  <span className="font-mono truncate">{confirmPort.shName || '(ausente)'}</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span style={{ color: theme.muted }}>Pasta:</span>
                  <span className="font-mono truncate">{confirmPort.folderName || '(ausente)'}</span>
                </div>
                <div className="flex justify-between gap-2">
                  <span style={{ color: theme.muted }}>Espaço liberado:</span>
                  <span className="font-semibold tabular-nums">
                    {formatBytes(confirmPort.sizeBytes)} ({confirmPort.filesCount} arquivos)
                  </span>
                </div>
                <div className="flex justify-between gap-2">
                  <span style={{ color: theme.muted }}>gamelist.xml:</span>
                  <span>{confirmPort.inGamelist ? 'Entrada será removida' : 'Não listado'}</span>
                </div>
              </div>

              <div className="flex items-center justify-end gap-2">
                <button
                  type="button"
                  disabled={deleting}
                  onClick={() => setConfirmPort(null)}
                  className="min-h-[38px] px-4 rounded-lg text-xs font-semibold cursor-pointer disabled:opacity-50"
                  style={{ backgroundColor: theme.elevated, color: theme.text }}
                >
                  Cancelar
                </button>
                <button
                  type="button"
                  disabled={deleting}
                  onClick={() => void handleConfirmDelete()}
                  className="min-h-[38px] px-4 rounded-lg text-xs font-semibold inline-flex items-center gap-1.5 cursor-pointer disabled:opacity-60"
                  style={{ backgroundColor: '#c93838', color: '#ffffff' }}
                >
                  {deleting ? <Loader2 size={14} className="animate-spin" /> : <Trash2 size={14} />}
                  <span>Excluir port</span>
                </button>
              </div>
            </div>
          </div>
        )}
      </div>
    );
  }
);
