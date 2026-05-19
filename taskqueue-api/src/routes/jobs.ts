import { Router } from 'express';
import { sendCommand } from "../protocol/client";

const router = Router();

router.post('/jobs', async (req, res) => {
  try { const result = await sendCommand('SUBMIT', req.body); res.json(result); }
  catch (err) { res.status(500).json({ error: (err as Error).message }); }
});

router.get('/jobs/:id', async (req, res) => {
  try { const result = await sendCommand('STATUS', { id: req.params.id }); res.json(result); }
  catch (err) { res.status(500).json({ error: (err as Error).message }); }
});

router.get('/jobs', async (req, res) => {
  try { const result = await sendCommand('LIST', {}); res.json(result); }
  catch (err) { res.status(500).json({ error: (err as Error).message }); }
});

router.delete('/jobs/:id', async (req, res) => {
  try { const result = await sendCommand('CANCEL', { id: req.params.id }); res.json(result);
  }
  catch (err) { res.status(500).json({ error: (err as Error).message }); }
});

router.get('/metrics', async (_req, res) => {
  try {
    const result = await sendCommand('METRICS', {});
    res.json(result);
  } catch (err) {
    res.status(500).json({ error: (err as Error).message });
  }
});

router.get('/health', (_req, res) => {
  res.json({ status: 'ok' });
});

export default router;