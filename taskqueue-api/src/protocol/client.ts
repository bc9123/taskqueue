import { Buffer } from 'buffer';
import net from 'net';

interface CommandRequest {
  command: string;
  data: unknown;
}

interface CommandResponse {
  success: boolean;
  data?: unknown;
  error?: string;
}

const OPTIONS: net.NetConnectOpts = {
  host: 'localhost',
  port: 9000
};

const ACQUIRE_TIMEOUT_MS = 5000;

class ConnectionPool {
  private available: net.Socket[] = [];
  private size: number;
  private current = 0;
  private waiters: Array<{ resolve: (socket: net.Socket) => void; reject: (err: Error) => void }> = [];

  constructor(size: number) {
    this.size = size;
  }

  async acquire(): Promise<net.Socket> {
    while (this.available.length > 0) {
      const sock = this.available.pop()!;
      if (!sock.destroyed) return sock;
    }

    if (this.current < this.size) {
      return this.createSocket();
    }

    return new Promise<net.Socket>((resolve, reject) => {
      const timer = setTimeout(() => {
        const idx = this.waiters.indexOf(waiter);
        if (idx !== -1) this.waiters.splice(idx, 1);
        reject(new Error(`Connection pool acquire timed out after ${ACQUIRE_TIMEOUT_MS}ms`));
      }, ACQUIRE_TIMEOUT_MS);

      const waiter = {
        resolve: (socket: net.Socket) => {
          clearTimeout(timer);
          resolve(socket);
        },
        reject
      };
      this.waiters.push(waiter);
    });
  }

  release(socket: net.Socket): void {
    if (socket.destroyed) {
      this.current--;
      this.tryWaiter();
      return;
    }
    const waiter = this.waiters.shift();
    if (waiter) {
      waiter.resolve(socket);
      return;
    }
    this.available.push(socket);
  }

  private tryWaiter(): void {
    if (this.waiters.length > 0 && this.current < this.size) {
      const waiter = this.waiters.shift()!;
      this.createSocket()
        .then(waiter.resolve)
        .catch(waiter.reject);
    }
  }

  private async createSocket(): Promise<net.Socket> {
    const sock = await createConnection();
    this.current++;

    sock.once('close', () => {
      this.current--;
      const idx = this.available.indexOf(sock);
      if (idx !== -1) this.available.splice(idx, 1);
      this.tryWaiter();
    });

    sock.once('error', () => {
      const idx = this.available.indexOf(sock);
      if (idx !== -1) this.available.splice(idx, 1);
    });

    return sock;
  }
}

function createConnection(): Promise<net.Socket> {
  return new Promise((resolve, reject) => {
    const client = net.createConnection(OPTIONS, () => {
      console.log('Connected to server');
      client.removeAllListeners('error');
      resolve(client);
    });

    client.once('error', (err) => reject(new Error(`Connection failed: ${err.message}`)));
  });
}

const pool = new ConnectionPool(50);

export async function sendCommand(command: string, data: unknown): Promise<unknown> {
  const client = await pool.acquire();

  return new Promise((resolve, reject) => {
    const request: CommandRequest = { command, data };
    let buffer = '';
    let settled = false;

    const cleanup = () => {
      client.removeAllListeners('data');
      client.removeAllListeners('error');
      client.removeAllListeners('close');
    };

    client.on('data', (chunk: Buffer) => {
      buffer += chunk.toString('utf-8');
      const newlineIndex = buffer.indexOf('\n');
      if (newlineIndex !== -1) {
        const message = buffer.slice(0, newlineIndex);
        settled = true;
        cleanup();
        pool.release(client);
        try {
          const response: CommandResponse = JSON.parse(message.trim());
          if (response.success) resolve(response.data);
          else reject(new Error(response.error || 'Unknown daemon error'));
        } catch {
          client.destroy();
          reject(new Error('Failed to parse JSON response from daemon'));
        }
      }
    });

    client.on('error', (err) => {
      cleanup();
      client.destroy();
      reject(new Error(`Socket error: ${err.message}`));
    });

    client.on('close', () => {
      if (!settled) {
        cleanup();
        reject(new Error('Connection closed prematurely'));
      }
    });

    client.write(JSON.stringify(request) + '\n');
  });
}