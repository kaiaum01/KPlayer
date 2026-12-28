import React from 'react';

export type R36SButton =
  | 'UP'
  | 'DOWN'
  | 'LEFT'
  | 'RIGHT'
  | 'A'
  | 'B'
  | 'X'
  | 'Y'
  | 'SELECT'
  | 'START'
  | 'L1'
  | 'R1'
  | 'L2'
  | 'R2'
  | 'L3'
  | 'R3'
  | 'L3_R3';

function DpadArrow({ dir }: { dir: 'UP' | 'DOWN' | 'LEFT' | 'RIGHT' }) {
  const rot = dir === 'UP' ? 0 : dir === 'RIGHT' ? 90 : dir === 'DOWN' ? 180 : 270;
  return (
    <svg
      width="12"
      height="12"
      viewBox="0 0 12 12"
      fill="currentColor"
      aria-hidden="true"
      style={{ transform: `rotate(${rot}deg)` }}
    >
      <path d="M6 2.2L10 8.8H2L6 2.2Z" />
    </svg>
  );
}

export function R36SControls({
  onPress,
}: {
  onPress: (btn: R36SButton) => void;
}) {
  const keycapCls =
    'active:scale-95 transition-all select-none cursor-pointer flex items-center justify-center font-bold border border-white/15 bg-gradient-to-b from-[#171a22] to-[#0a0c10] hover:from-[#222631] hover:to-[#11141a] shadow-[inset_0_1px_0_rgba(255,255,255,0.16),0_2px_6px_rgba(0,0,0,0.85)]';

  return (
    <div className="w-full max-w-[680px] flex items-center justify-between gap-3 px-4 py-3 rounded-2xl bg-gradient-to-b from-[#0b0d12] to-[#030406] border border-white/12 shadow-[inset_0_1px_0_rgba(255,255,255,0.12),0_12px_32px_rgba(0,0,0,0.9)]">
      {/* Left: L1/L2/L3 + D-Pad */}
      <div className="flex items-center gap-3">
        <div className="flex flex-col gap-1.5">
          <button
            type="button"
            onClick={() => onPress('L1')}
            title="L1 (Anterior / [ )"
            className={`${keycapCls} px-2.5 py-1.5 rounded-lg text-[11px] tracking-wide text-zinc-100`}
          >
            L1
          </button>
          <button
            type="button"
            onClick={() => onPress('L2')}
            title="L2 (Voltar música no Mini-Player / PageUp)"
            className={`${keycapCls} px-2.5 py-1.5 rounded-lg text-[11px] tracking-wide text-zinc-300`}
          >
            L2
          </button>
          <button
            type="button"
            onClick={() => onPress('L3')}
            title="L3 (Clique analógico esquerdo — use L3+R3 para abrir o Mini-Player)"
            className="active:scale-95 transition-all select-none cursor-pointer flex items-center justify-center font-bold px-2.5 py-1 rounded-full text-[10px] text-[#1dd760] border border-[#1dd760]/40 bg-gradient-to-b from-[#0e1a13] to-[#050a07] hover:from-[#152a1d] shadow-[inset_0_1px_0_rgba(29,215,96,0.28)]"
          >
            L3
          </button>
        </div>

        <div className="grid grid-cols-3 grid-rows-3 gap-[3px] w-[90px] h-[90px] p-1 rounded-2xl bg-[#050608] border border-white/10 shadow-[inset_0_2px_6px_rgba(0,0,0,0.9)]">
          <div />
          <button
            type="button"
            onClick={() => onPress('UP')}
            title="Cima (↑)"
            className={`${keycapCls} rounded-t-md rounded-b-[2px] text-zinc-200`}
          >
            <DpadArrow dir="UP" />
          </button>
          <div />
          <button
            type="button"
            onClick={() => onPress('LEFT')}
            title="Esquerda (←)"
            className={`${keycapCls} rounded-l-md rounded-r-[2px] text-zinc-200`}
          >
            <DpadArrow dir="LEFT" />
          </button>
          <div className="rounded-sm bg-[#0b0d12] flex items-center justify-center">
            <span className="w-2.5 h-2.5 rounded-full bg-black border border-white/10 shadow-inner" />
          </div>
          <button
            type="button"
            onClick={() => onPress('RIGHT')}
            title="Direita (→)"
            className={`${keycapCls} rounded-r-md rounded-l-[2px] text-zinc-200`}
          >
            <DpadArrow dir="RIGHT" />
          </button>
          <div />
          <button
            type="button"
            onClick={() => onPress('DOWN')}
            title="Baixo (↓)"
            className={`${keycapCls} rounded-b-md rounded-t-[2px] text-zinc-200`}
          >
            <DpadArrow dir="DOWN" />
          </button>
          <div />
        </div>
      </div>

      {/* Center: SELECT / START + L3+R3 Mini-Player Combo */}
      <div className="flex flex-col items-center gap-2">
        <span className="text-[10px] font-semibold tracking-[0.22em] text-zinc-500">
          R36S · OLED Blade
        </span>
        <div className="flex items-center gap-2.5">
          <button
            type="button"
            onClick={() => onPress('SELECT')}
            title="SELECT (Opções / Tab)"
            className={`${keycapCls} px-3.5 py-1.5 rounded-full text-[10px] tracking-wider text-zinc-200`}
          >
            SELECT
          </button>
          <button
            type="button"
            onClick={() => onPress('START')}
            title="START (Pausar / P)"
            className={`${keycapCls} px-3.5 py-1.5 rounded-full text-[10px] tracking-wider text-zinc-200`}
          >
            START
          </button>
        </div>
        <button
          type="button"
          onClick={() => onPress('L3_R3')}
          title="L3 + R3 (Abrir/Fechar Mini-Player KPlayer no Jogo / F8)"
          className="active:scale-95 transition-all select-none cursor-pointer flex items-center justify-center font-bold px-3 py-1 rounded-lg bg-gradient-to-b from-[#1dd760]/20 to-[#1dd760]/10 hover:from-[#1dd760]/30 hover:to-[#1dd760]/15 text-[10px] font-mono tracking-wider text-[#38e578] border border-[#1dd760]/45 shadow-[inset_0_1px_0_rgba(255,255,255,0.16)]"
        >
          L3 + R3 · Mini-Player (F8)
        </button>
        <span className="text-[9.5px] text-zinc-500 hidden sm:inline">
          Setas · Enter(B) · Backspace(A) · Espaço(X) · M(Y) · F8(L3+R3)
        </span>
      </div>

      {/* Right: ABXY + R1/R2/R3 */}
      <div className="flex items-center gap-3">
        <div className="grid grid-cols-3 grid-rows-3 gap-[3px] w-[90px] h-[90px] p-1 rounded-2xl bg-[#050608] border border-white/10 shadow-[inset_0_2px_6px_rgba(0,0,0,0.9)]">
          <div />
          <button
            type="button"
            onClick={() => onPress('X')}
            title="X (Espaço)"
            className={`${keycapCls} rounded-full text-sky-300 text-xs`}
          >
            X
          </button>
          <div />
          <button
            type="button"
            onClick={() => onPress('Y')}
            title="Y (M)"
            className={`${keycapCls} rounded-full text-amber-300 text-xs`}
          >
            Y
          </button>
          <div />
          <button
            type="button"
            onClick={() => onPress('A')}
            title="A — Voltar (Backspace)"
            className={`${keycapCls} rounded-full text-rose-400 text-xs`}
          >
            A
          </button>
          <div />
          <button
            type="button"
            onClick={() => onPress('B')}
            title="B — Confirmar (Enter)"
            className="active:scale-95 transition-all select-none cursor-pointer flex items-center justify-center font-extrabold rounded-full bg-gradient-to-b from-[#34e875] to-[#17b24f] hover:from-[#49f085] hover:to-[#1cc95b] text-black text-xs border border-[#72f59f]/50 shadow-[inset_0_1px_0_rgba(255,255,255,0.48),0_0_12px_rgba(29,215,96,0.38)]"
          >
            B
          </button>
          <div />
        </div>

        <div className="flex flex-col gap-1.5">
          <button
            type="button"
            onClick={() => onPress('R1')}
            title="R1 (Próxima / ] )"
            className={`${keycapCls} px-2.5 py-1.5 rounded-lg text-[11px] tracking-wide text-zinc-100`}
          >
            R1
          </button>
          <button
            type="button"
            onClick={() => onPress('R2')}
            title="R2 (Pular música no Mini-Player / PageDown)"
            className={`${keycapCls} px-2.5 py-1.5 rounded-lg text-[11px] tracking-wide text-zinc-300`}
          >
            R2
          </button>
          <button
            type="button"
            onClick={() => onPress('R3')}
            title="R3 (Clique analógico direito — use L3+R3 para abrir o Mini-Player)"
            className="active:scale-95 transition-all select-none cursor-pointer flex items-center justify-center font-bold px-2.5 py-1 rounded-full text-[10px] text-[#1dd760] border border-[#1dd760]/40 bg-gradient-to-b from-[#0e1a13] to-[#050a07] hover:from-[#152a1d] shadow-[inset_0_1px_0_rgba(29,215,96,0.28)]"
          >
            R3
          </button>
        </div>
      </div>
    </div>
  );
}
