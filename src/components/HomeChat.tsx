import React, { useEffect, useImperativeHandle, useRef, useState } from 'react';
import { ArrowUp, ChevronRight, Sparkles, Square, Trash2, X } from 'lucide-react';
import type { KpTheme } from '../themes';
import type { R36SButton } from './R36SControls';

type Message = { role: 'assistant' | 'user'; content: string; sources?: {title:string;url:string}[] };
export type ChatControls = { press: (button: R36SButton) => boolean; open: () => void };

export const HomeChat = React.forwardRef<ChatControls, { theme: KpTheme; focused: boolean }>(
  function HomeChat({ theme, focused }, ref) {
    const [open, setOpen] = useState(false);
    const [messages, setMessages] = useState<Message[]>([]);
    const [draft, setDraft] = useState('');
    const [error, setError] = useState('');
    const [busy, setBusy] = useState(false);
    const pending = useRef<AbortController | null>(null);
    const input = useRef<HTMLInputElement>(null);
    const list = useRef<HTMLDivElement>(null);
    const accent = theme.accent;
    const ink = theme.accentFg ?? theme.bg;
    const cancel = () => {
      pending.current?.abort();
      pending.current = null;
      setBusy(false);
    };
    function close() { cancel(); setOpen(false); }
    function clear() { cancel(); setDraft(''); setMessages([]); setError(''); input.current?.focus(); }
    useEffect(() => () => pending.current?.abort(), []);
    useEffect(() => {
      if (list.current) list.current.scrollTop = list.current.scrollHeight;
    }, [open, messages, busy, error]);
    async function send() {
      if (pending.current || !draft.trim()) return;
      const question: Message = { role: 'user', content: draft.trim() };
      const controller = new AbortController();
      pending.current = controller;
      setBusy(true);
      setError('');
      try {
        const response = await fetch('/api/preview/ai/chat', {
          method: 'POST', headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ messages: [...messages.slice(-8).map(({role,content}) => ({role,content})), question] }),
          signal: controller.signal, credentials: 'omit', redirect: 'error'
        });
        if (response.status === 429) throw Error('Limite de mensagens atingido. Tente em um minuto.');
        if (response.status === 503 || response.status === 404) throw Error('Abra a prévia com IA no computador para conversar.');
        if (!response.ok) throw Error('Não consegui responder agora. Tente novamente.');
        const { answer, sources } = await response.json();
        if (!answer || typeof answer !== 'string') throw Error('Resposta vazia. Tente novamente.');
        if (pending.current !== controller) return;
        setMessages([...messages.slice(-38), question, { role: 'assistant', content: answer, sources }]);
        setDraft('');
      } catch (e) {
        if (!controller.signal.aborted) setError(e instanceof Error && e.name === 'Error' ? e.message : 'Verifique sua conexão e tente novamente.');
      } finally {
        if (pending.current === controller) {
          pending.current = null;
          setBusy(false);
          input.current?.focus();
        }
      }
    }
    useImperativeHandle(ref, () => ({
      open: () => setOpen(true),
      press(btn) {
        if (!open) return false;
        if (btn === 'A') close();
        if (btn === 'B' || btn === 'Y') { if (draft.trim()) void send(); else input.current?.focus(); }
        if (btn === 'UP' || btn === 'DOWN') list.current?.scrollBy(0, btn === 'UP' ? -90 : 90);
        return true;
      }
    }));
    return <>
      <button type="button" onClick={() => setOpen(true)} aria-label="Conversar com a IA"
        className="flex shrink-0 items-center w-full gap-3 rounded-xl px-3 h-[clamp(38px,10cqh,52px)] text-left cursor-pointer"
        style={{ background: `linear-gradient(105deg, color-mix(in srgb, ${accent} 15%, ${theme.panel}), ${theme.panel} 70%)`,
          border: `1px solid color-mix(in srgb, ${accent} 34%, transparent)`, outline: focused ? `2px solid ${accent}` : undefined }}>
        <Sparkles size={20} color={accent} className="shrink-0" />
        <span className="font-bold text-sm shrink-0" style={{color:theme.text}}>K IA</span>
        <span className="truncate border-l pl-3 text-xs" style={{color:theme.muted,borderColor:theme.elevated}}>
          {messages.length ? 'Continuar conversa' : 'Pergunte sobre músicas, filmes ou qualquer assunto'}
        </span>
        <ChevronRight size={18} color={accent} className="ml-auto shrink-0"/>
      </button>
      {open && <section role="dialog" aria-modal="true" aria-label="Chat com K IA"
        className="absolute inset-0 z-50 flex flex-col p-3 gap-2" style={{ background: theme.bg, color:theme.text }}>
        <header className="flex items-center gap-2">
          <Sparkles size={20} color={accent}/><strong>K IA</strong>
          <span className="text-xs truncate" style={{color:theme.muted}}>Nemotron · Pesquisa online</span>
          <button className="ml-auto p-2 cursor-pointer" onClick={clear} aria-label="Limpar conversa"><Trash2 size={17}/></button>
          <button className="p-2 cursor-pointer" onClick={close} aria-label="Fechar conversa"><X size={20}/></button>
        </header>
        <div ref={list} role="log" className="flex-1 overflow-y-auto min-h-0 kp-scroll px-1 text-sm">
          {!messages.length && !busy && <div className="min-h-full flex flex-col justify-center items-start gap-3 px-3">
            <h2 className="text-xl font-bold">O que você quer descobrir?</h2>
            <p className="text-xs" style={{color:theme.muted}}>A NVIDIA recebe sua pergunta e até quatro trocas anteriores. A pesquisa usa Bing, Google Notícias ou Wikipédia. Evite dados pessoais.</p>
            <div className="flex flex-wrap gap-2">{['Indique três artistas de jazz', 'Como funciona o rádio?', 'Filmes para o fim de semana'].map(q =>
              <button key={q} className="text-xs px-3 py-2 rounded-xl cursor-pointer" style={{background:theme.panel,color:accent}}
                onClick={() => {setDraft(q); input.current?.focus();}}>{q}</button>)}</div>
          </div>}
          {messages.map((m,i) => <p key={i} className="w-fit max-w-[88%] my-2 p-3 rounded-2xl whitespace-pre-wrap break-words"
            style={m.role === 'user' ? { background:accent,color:ink,marginLeft:'auto' } : {background:theme.panel}}>{m.content}
            {m.sources?.map((s,j) => <a key={s.url} className="block mt-2 text-xs underline" style={{color:accent}}
              href={s.url} target="_blank" rel="noopener noreferrer">[{j+1}] {s.title}</a>)}
          </p>)}
          {busy && <><p className="text-right py-2 break-words">{draft}</p><p role="status" style={{color:accent}}>Pesquisando na internet…</p></>}
        </div>
        {error && <p role="alert" className="text-xs">{error}</p>}
        <form className="flex gap-2 p-1 rounded-xl" style={{background:theme.panel}} onSubmit={e=>{e.preventDefault();void send();}}>
          <input ref={input} autoFocus autoComplete="off" aria-label="Mensagem" className="flex-1 min-w-0 px-3 text-sm outline-none"
            placeholder="Escreva sua pergunta…" maxLength={600} value={draft} readOnly={busy}
            onKeyDown={e=>{if(e.key==='Escape')close();}} onChange={e=>setDraft(e.target.value)}/>
          <button type={busy?'button':'submit'} onClick={busy?cancel:undefined} disabled={!busy&&!draft.trim()}
            className="rounded-lg p-2.5 cursor-pointer disabled:opacity-50" style={{background:accent,color:ink}} aria-label={busy?'Parar resposta':'Enviar'}>
            {busy?<Square size={18}/>:<ArrowUp size={18}/>}
          </button>
        </form>
      </section>}
    </>;
  }
);
