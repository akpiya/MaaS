import React, { useEffect, useRef } from 'react';
import * as THREE from 'three';
import { OBJLoader } from 'three/examples/jsm/loaders/OBJLoader';
import * as BufferGeometryUtils from 'three/examples/jsm/utils/BufferGeometryUtils';

interface MeshViewerProps {
  file: File | null;
  onUpload?: (file: File) => void;
}

const MeshViewer: React.FC<MeshViewerProps> = ({ file, onUpload }) => {
  const mountRef = useRef<HTMLDivElement>(null);
  const sceneRef = useRef<THREE.Scene | null>(null);
  const rendererRef = useRef<THREE.WebGLRenderer | null>(null);
  const cameraRef = useRef<THREE.PerspectiveCamera | null>(null);
  const meshRef = useRef<THREE.Object3D | null>(null);
  const lastFileRef = useRef<string | null>(null);
  const [isMeshLoaded, setIsMeshLoaded] = React.useState(false);
  

  useEffect(() => {
    if (!mountRef.current) return;
    
    // Clear any existing content
    mountRef.current.innerHTML = '';
    
    // Dispose of existing renderer if it exists
    if (rendererRef.current) {
      rendererRef.current.dispose();
      rendererRef.current = null;
    }

    // Scene setup
    const scene = new THREE.Scene();
    scene.background = new THREE.Color(0xf0f0f0);
    sceneRef.current = scene;

    // Camera setup
    const aspect = mountRef.current.clientWidth / mountRef.current.clientHeight || 1;
    const camera = new THREE.PerspectiveCamera(75, aspect, 0.1, 1000);
    camera.position.set(5, 5, 5);
    camera.lookAt(0, 0, 0);
    cameraRef.current = camera;

    // Renderer setup
    const renderer = new THREE.WebGLRenderer({ antialias: true });
    // Use container dimensions, fallback to reasonable defaults
    const canvasWidth = mountRef.current.clientWidth || 800;
    const canvasHeight = mountRef.current.clientHeight || 450;
    renderer.setSize(canvasWidth, canvasHeight);
    renderer.shadowMap.enabled = true;
    renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    renderer.domElement.style.display = 'block';
    renderer.domElement.style.width = '100%';
    renderer.domElement.style.height = '100%';
    renderer.domElement.style.margin = '0';
    renderer.domElement.style.padding = '0';
    rendererRef.current = renderer;

    // Lighting
    const ambientLight = new THREE.AmbientLight(0x404040, 0.6);
    scene.add(ambientLight);

    const directionalLight = new THREE.DirectionalLight(0xffffff, 0.8);
    directionalLight.position.set(10, 10, 5);
    directionalLight.castShadow = true;
    scene.add(directionalLight);

    // Controls (basic mouse rotation)
    let isMouseDown = false;
    let mouseX = 0;
    let mouseY = 0;

    const handleMouseDown = (event: MouseEvent) => {
      isMouseDown = true;
      mouseX = event.clientX;
      mouseY = event.clientY;
    };

    const handleMouseUp = () => {
      isMouseDown = false;
    };

    const handleMouseMove = (event: MouseEvent) => {
      if (!isMouseDown || !meshRef.current) return;

      const deltaX = event.clientX - mouseX;
      const deltaY = event.clientY - mouseY;

      meshRef.current.rotation.y += deltaX * 0.01;
      meshRef.current.rotation.x += deltaY * 0.01;

      mouseX = event.clientX;
      mouseY = event.clientY;
    };

    const handleWheel = (event: WheelEvent) => {
      event.preventDefault();
      const scale = event.deltaY > 0 ? 0.9 : 1.1;
      camera.position.multiplyScalar(scale);
    };

    mountRef.current.appendChild(renderer.domElement);
    mountRef.current.addEventListener('mousedown', handleMouseDown);
    mountRef.current.addEventListener('mouseup', handleMouseUp);
    mountRef.current.addEventListener('mousemove', handleMouseMove);
    mountRef.current.addEventListener('wheel', handleWheel);

    // Animation loop
    const animate = () => {
      requestAnimationFrame(animate);
      renderer.render(scene, camera);
    };
    animate();

    // Cleanup
    return () => {
      const currentMount = mountRef.current;
      if (currentMount && renderer.domElement && currentMount.contains(renderer.domElement)) {
        currentMount.removeChild(renderer.domElement);
      }
      renderer.dispose();
    };
  }, []);

  useEffect(() => {
    if (!file || !sceneRef.current) return;
    
    // Prevent duplicate processing of the same file
    const fileKey = `${file.name}-${file.size}-${file.lastModified}`;
    if (lastFileRef.current === fileKey) {
      return;
    }
    lastFileRef.current = fileKey;
    setIsMeshLoaded(false); // Reset loaded state for new file
    
    // Clear ALL mesh objects from scene (keep lights)
    const objectsToRemove: THREE.Object3D[] = [];
    
    // Use a for loop to avoid issues with array modification during iteration
    for (let i = sceneRef.current.children.length - 1; i >= 0; i--) {
      const child = sceneRef.current.children[i];
      if (child.type === 'Mesh' || child.type === 'Group' || child.type === 'Object3D') {
        objectsToRemove.push(child);
      }
    }
    
    objectsToRemove.forEach((obj) => {
      sceneRef.current!.remove(obj);
      // Recursively dispose all geometry and materials
      obj.traverse((child) => {
        if (child instanceof THREE.Mesh) {
          if (child.geometry) child.geometry.dispose();
          if (child.material) {
            if (Array.isArray(child.material)) {
              child.material.forEach(material => material.dispose());
            } else {
              child.material.dispose();
            }
          }
        }
      });
    });
    
    meshRef.current = null;

    // Load OBJ file
    const loader = new OBJLoader();
    const reader = new FileReader();

    reader.onload = (event) => {
      if (!event.target?.result || !sceneRef.current) return;

      try {
        const objContent = event.target.result as string;
        const loadedObject = loader.parse(objContent);

        // Create a single mesh by merging all geometries
        const geometries: THREE.BufferGeometry[] = [];
        loadedObject.traverse((child) => {
          if (child instanceof THREE.Mesh) {
            const geometry = child.geometry.clone();
            geometry.applyMatrix4(child.matrixWorld);
            geometries.push(geometry);
          }
        });
        if (geometries.length === 0) return;

        // Merge all geometries into one
        const mergedGeometry = BufferGeometryUtils.mergeGeometries(geometries);
        if (!mergedGeometry) return;

        // Center the geometry itself (not just the mesh position)
        mergedGeometry.computeBoundingBox();
        if (mergedGeometry.boundingBox) {
          const center = new THREE.Vector3();
          mergedGeometry.boundingBox.getCenter(center);
          mergedGeometry.translate(-center.x, -center.y, -center.z);
        }

        // Create single mesh
        const material = new THREE.MeshLambertMaterial({ 
          color: 0x00ff00,
          wireframe: false 
        });
        
        const singleMesh = new THREE.Mesh(mergedGeometry, material);
        singleMesh.castShadow = true;
        singleMesh.receiveShadow = true;

        // Scale to fit viewport (normalize to size 2)
        const box = new THREE.Box3().setFromObject(singleMesh);
        const size = box.getSize(new THREE.Vector3());
        const maxDim = Math.max(size.x, size.y, size.z);
        singleMesh.scale.setScalar(2 / maxDim);

        sceneRef.current.add(singleMesh);
        meshRef.current = singleMesh;
        setIsMeshLoaded(true);

        // Set consistent camera position (since all meshes are now size 2)
        if (cameraRef.current) {
          const distance = 1.3; // Very close zoom
          cameraRef.current.position.set(distance, distance, distance);
          cameraRef.current.lookAt(0, 0, 0);
        }
      } catch (error) {
        console.error('Error loading OBJ file:', error);
        alert('Error loading OBJ file. Please check the file format.');
      }
    };

    reader.readAsText(file);
  }, [file]);

  const handleUpload = () => {
    if (file && onUpload) {
      onUpload(file);
    }
  };

  return (
    <div className="mesh-viewer">
      <div 
        ref={mountRef} 
        style={{ 
          width: '100%', 
          height: '450px', 
          border: '1px solid #ccc',
          borderRadius: '4px',
          boxSizing: 'border-box',
          padding: '0',
          margin: '0'
        }} 
      />
      {isMeshLoaded && onUpload && (
        <div style={{ marginTop: '10px', textAlign: 'center' }}>
          <button 
            onClick={handleUpload}
            style={{
              backgroundColor: '#007bff',
              color: 'white',
              border: 'none',
              padding: '10px 20px',
              borderRadius: '4px',
              cursor: 'pointer',
              fontSize: '16px'
            }}
          >
            Upload to Service
          </button>
        </div>
      )}
    </div>
  );
};

export default MeshViewer;