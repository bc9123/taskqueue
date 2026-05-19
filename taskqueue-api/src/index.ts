import express from 'express';
import jobsRouter from './routes/jobs';

const app = express();
const port = 3000;

app.use(express.json());

app.use('/', jobsRouter);

app.listen(port, () => {
  console.log(`API server running on port ${port}`);
});

process.on('unhandledRejection', (err) => {
  console.error('Unhandled rejection:', err);
});