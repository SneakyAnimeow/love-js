import { defineConfig, type DefaultTheme } from 'vitepress'
import { existsSync, readFileSync } from 'node:fs'
import { dirname, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const __dirname = dirname(fileURLToPath(import.meta.url))

function loadApiSidebar(): DefaultTheme.SidebarItem[] {
  const apiSidebarPath = resolve(__dirname, 'api-sidebar.json')

  if (existsSync(apiSidebarPath)) {
    try {
      const parsed = JSON.parse(readFileSync(apiSidebarPath, 'utf-8'))
      if (Array.isArray(parsed)) {
        return parsed as DefaultTheme.SidebarItem[]
      }
    } catch (error) {
      console.warn(
        `[love-js wiki] Failed to parse ${apiSidebarPath}, using fallback sidebar:`,
        error
      )
    }
  }

  return [
    {
      text: 'API Reference',
      items: [{ text: 'API Overview', link: '/api/' }]
    }
  ]
}

export default defineConfig({
  base: '/love-js/',
  title: 'love-js',
  description: 'LÖVE 11.5 2D & 3D Game Framework on Node.js & TypeScript',
  cleanUrls: false,
  lastUpdated: true,
  ignoreDeadLinks: false,
  head: [
    ['link', { rel: 'icon', type: 'image/svg+xml', href: '/love-js/favicon.svg' }],
    ['meta', { name: 'theme-color', content: '#EA316E' }]
  ],
  themeConfig: {
    logo: '/logo.svg',
    search: {
      provider: 'local'
    },
    nav: [
      { text: 'Guide', link: '/guide/getting-started' },
      { text: 'API Reference', link: '/api/' },
      { text: 'Native Builds', link: '/guide/packaging' },
      { text: 'Migrating from Lua', link: '/guide/migrating-from-lua' },
      {
        text: 'v11.6',
        items: [
          { text: 'npm (@love-js/love)', link: 'https://www.npmjs.com/package/@love-js/love' },
          { text: 'GitHub Releases', link: 'https://github.com/SneakyAnimeow/love-js/releases' },
          { text: 'Upstream LÖVE 11.5', link: 'https://love2d.org/' },
          { text: 'LÖVR (3D API Inspiration)', link: 'https://lovr.org/' }
        ]
      }
    ],
    sidebar: {
      '/guide/': [
        {
          text: 'Getting Started',
          items: [
            { text: 'Introduction & Quick Start', link: '/guide/getting-started' },
            { text: 'Callbacks & Game Loop', link: '/guide/callbacks' },
            { text: 'Configuration (conf.ts)', link: '/guide/config' },
            { text: 'Hot Reload & Dev Workflow', link: '/guide/hot-reload' }
          ]
        },
        {
          text: '3D Engine',
          items: [
            { text: '3D Graphics & Physics (love.d3)', link: '/guide/3d' }
          ]
        },
        {
          text: 'Distribution & Porting',
          items: [
            { text: 'Self-Contained Native Builds', link: '/guide/packaging' },
            { text: 'Migrating from Lua LÖVE', link: '/guide/migrating-from-lua' },
            { text: 'Building from Source', link: '/guide/building-from-source' }
          ]
        }
      ],
      '/api/': loadApiSidebar()
    },
    socialLinks: [
      { icon: 'github', link: 'https://github.com/SneakyAnimeow/love-js' }
    ],
    editLink: {
      pattern: 'https://github.com/SneakyAnimeow/love-js/edit/lovejs/wiki/:path',
      text: 'Edit this page on GitHub'
    },
    footer: {
      message: 'love-js additions licensed under MIT · Upstream LÖVE 11.5 C++ core licensed under Zlib.',
      copyright: 'Copyright © 2026 SneakyAnimeow & LÖVE Development Team'
    }
  }
})
