export function aiChat(messages: unknown, key: string, signal: AbortSignal): Promise<{ status: number; answer?: string; error?: string }>;
export function aiSearch(request: Request, env: {
  NVIDIA_API_KEY: string;
  AI_LIMIT: { limit(input: { key: string }): Promise<{ success: boolean }> };
}): Promise<Response>;
