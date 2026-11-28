import '@fontsource-variable/geist';
import '@fontsource-variable/geist-mono';
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import MaazXApp from './MaazXApp';
import './styles.css';

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <MaazXApp />
  </StrictMode>,
);
