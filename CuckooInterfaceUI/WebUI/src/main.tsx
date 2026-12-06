import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'

import './styles.css'
import App from './app'
import { GlassStyles } from '@/components/liquid-glass'

const container = document.getElementById('root')
if (!container) throw new Error('#root 未找到')

createRoot(container).render(
  <StrictMode>
    <GlassStyles />
    <App />
  </StrictMode>,
)
