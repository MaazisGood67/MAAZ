import '@fontsource-variable/geist';
import '@fontsource-variable/geist-mono';
import { StrictMode } from 'react';
import { createRoot } from 'react-dom/client';
import MAAZApp from './MAAZApp';
import './styles.css';

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <MAAZApp />
  </StrictMode>,
);
